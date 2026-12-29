#!/usr/bin/env python3
"""Apply unchanged 041 performance gates to genuine matched Android trial logs."""
import argparse,io,json,math,pathlib,re,statistics,sys,tempfile,zipfile
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"nds040"))
from compare import parse,pct
PAIR="8a96284eb403f38d9bb07a21c6db609aa1a930b26443ec8bb0bf648849213c39"
ORDER=("control","candidate","candidate","control","control","candidate")
def need(ok,msg):
    if not ok:raise ValueError(msg)
def analyze(p):
    with zipfile.ZipFile(p) as z:
        names=z.namelist();need(len(names)==len(set(names)) and all(not n.startswith("/") and ".." not in pathlib.PurePosixPath(n).parts and "\\" not in n for n in names),"Unsafe archive")
        need(sum(x.file_size for x in z.infolist())<=20*1024*1024,"Oversize report")
        def read(n):return z.read(n).decode("utf-8")
        device=read("device.txt");need("Fixture_sha=ea0f91e06f14482a2bc5a677fb9857d188663f20b35ffcae7fdc27dc211395d8" in device,"Fixture mismatch")
        initial=int(re.search(r"Thermal_initial=(\d+)",device)[1]);need(initial in (0,1),"Initial thermal condition invalid")
        series=read("series.log");need("All six runs complete" in series,"Incomplete series")
        rs=[]
        with tempfile.TemporaryDirectory() as tmp:
            for i,v in enumerate(ORDER,1):
                prefix=f"run{i:02}-{v}/";life=read(prefix+"lifecycle.txt")
                need("NORMAL_EXIT" in life and "INTERRUPTED" not in life,"Interrupted run "+str(i))
                samples=re.findall(r"THERMAL (-?\d+)",life);need(bool(samples) and all(int(x)==initial for x in samples),"Mid-run thermal change or missing samples")
                need(read(prefix+"exit.txt").strip()=="runtime_exit=0","Incomplete native exit")
                start=dict(x.split("=",1) for x in read(prefix+"device-start.txt").splitlines())
                end=dict(x.split("=",1) for x in read(prefix+"device-end.txt").splitlines())
                need(start==end and int(start["thermal"])==initial,"Display/thermal condition changed")
                log=read(prefix+"runtime.log");path=pathlib.Path(tmp)/"log.txt";path.write_text(log)
                h,w,t=parse(path);need(h["pair"]==PAIR and h["variant"]==v and h["driver"] not in ("dummy","none"),"Wrong identity or nonphysical audio backend")
                m=re.search(r"\[sdl\] soak: frames=(\d+) seconds=([\d.]+) fps=([\d.]+) audio_started=(\d+) queue_errors=(\d+) underruns=(\d+).*?frame_fnv=\(([^)]+)\)",log)
                need(m and int(m[1])==960 and int(m[4])==1 and int(m[5])==0 and int(m[6])==t["underruns"] and t["frames"]==960,"Invalid soak")
                need(w[-1]["synthetic1"]==0 and w[-1]["governor1"]==0,"Policy changed")
                cb={x["quantum"] for x in w};need(len(cb)==1 and min(cb)>0,"Changed callback quantum")
                all_s=[s for x in w for s in x["samples"]]
                need(len(all_s)==960 and all(not(s[4]&8) and (s[4]&16) for s in all_s),"Turbo or missing audio")
                phase={}
                for name,lo,hi in (("light",90,210),("heavy",270,690),("recovery",750,930)):
                    ss=all_s[lo-1:hi];core=[s[0] for s in ss];total=[s[0]+s[1] for s in ss];gap=[s[3] for s in ss]
                    phase[name]={"frames":len(ss),"median":statistics.median(core)/1000,"p95":pct(core,.95),"work_p99":pct(total,.99),"interval_p99":pct(gap,.99),
                                 "over50":sum(x>50000 for x in gap),"over100":sum(x>100000 for x in gap)}
                rs.append(dict(variant=v,fps=float(m[3]),underruns=t["underruns"],extensions=t["extended"]-int(h["extended"]),
                    skips=sum(bool(s[4]&1) for s in all_s),frame_hash=m[7],settings=start,driver=h["driver"],rate=h["rate"],quantum=next(iter(cb)),phases=phase))
        for key in ("settings","driver","rate","quantum","frame_hash"):need(all(r[key]==rs[0][key] for r in rs),"Unmatched "+key)
        pairs=[]
        for i in range(0,6,2):
            c,d=sorted(rs[i:i+2],key=lambda r:r["variant"],reverse=True);need(c["variant"]=="control","Incorrect pair")
            a,b=c["phases"]["heavy"],d["phases"]["heavy"]
            gates={"heavy_p95_improves_5pct":b["p95"]<=a["p95"]*.95,"work_p99_no_regression":b["work_p99"]<=a["work_p99"]+.5,
              "cadence_p99_no_regression":b["interval_p99"]<=a["interval_p99"]+1,
              "long_gaps_no_regression":b["over50"]<=a["over50"] and b["over100"]<=a["over100"],
              "underruns_no_regression":d["underruns"]<=c["underruns"],"extension_no_regression":d["extensions"]<=c["extensions"],"skip_no_regression":d["skips"]<=c["skips"],"fps_no_regression":d["fps"]>=c["fps"]-.5}
            pairs.append(dict(control=c,candidate=d,checks=gates,heavy_p95_change_pct=(b["p95"]/a["p95"]-1)*100))
        return {"device_claim":device,"pair":PAIR,"decision":"GENERIC_ANDROID_SCREEN_PROMISING" if all(all(x["checks"].values()) for x in pairs) else "HOLD",
          "median_heavy_p95_change_pct":statistics.median(x["heavy_p95_change_pct"] for x in pairs),"pairs":pairs,
          "scope":"Independent generic Android fixture and renderer-only comparison; not evidence of title-specific acceleration, subjective audio quality, game parity or save compatibility."}
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("report",type=pathlib.Path);a=p.parse_args()
    try:print(json.dumps(analyze(a.report),indent=2))
    except (ValueError,AttributeError,KeyError,OSError,zipfile.BadZipFile) as ex:p.exit(2,"UNQUALIFIED: "+str(ex)+"\n")
