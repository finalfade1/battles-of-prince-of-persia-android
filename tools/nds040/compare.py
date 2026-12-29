#!/usr/bin/env python3
"""Compute real aggregate percentiles from the identical 040 per-frame samples.
User-described matched Windows, not automatic scene detection."""
import argparse,json,math,re,statistics
from pathlib import Path
RENDER={"control":"de55d8fa0e4f2cfe4c1570b28c9f76f7d8a983d3441f28b87174580c7f5f5e2a",
        "candidate":"9f44a11c7aa04c706d2f46b1ea189a0d818efb378c333ed875bb8c0b26584e21"}
def require(ok,msg):
    if not ok:raise ValueError(msg)
def parse(path):
    header=end=None;windows=[]
    for line in Path(path).read_text(errors="replace").splitlines():
        m=re.search(r"\[nds040-(session|window|end)\]\s+(.*)",line)
        if not m:continue
        kind=m.group(1);tokens=m.group(2).split();pairs=[t.split("=",1) for t in tokens]
        require(all(len(x)==2 for x in pairs),"Malformed 040 line")
        r=dict(pairs);require(len(r)==len(pairs),"Duplicate field")
        if kind=="session":
            require(header is None and end is None and not windows,"More than one session: export only one")
            header=r
            require(r["schema"]=="1" and r["variant"] in RENDER and r["renderer"]==RENDER[r["variant"]],"Unexpected runtime identity")
            require(re.fullmatch("[0-9a-f]{64}",r["pair"]) and int(r["rate"])>0 and int(r["clock"])>0 and r["driver"]!="none","Invalid session header")
        elif kind=="window":
            require(header is not None and end is None,"Window outside session")
            s=[tuple(map(int,x.split(":"))) for x in r.pop("samples").split(",")]
            r={k:int(v) for k,v in r.items()}
            require(r["valid"]==1 and 1<=r["n"]<=120 and len(s)==r["n"],"Invalid window/count")
            require(all(len(x)==5 and min(x)>=0 and x[4]<=31 for x in s),"Invalid sample")
            require(r["seq"]==len(windows) and r["first"]==1+(windows[-1]["last"] if windows else 0)
                and r["last"]-r["first"]+1==len(s),"Dropped/repeated frames or window")
            require(r["start_us"]==(windows[-1]["end_us"] if windows else 0) and r["end_us"]>r["start_us"],"Invalid window clock")
            require(abs(sum(x[3] for x in s)-(r["end_us"]-r["start_us"]))<=len(s)+1,"Frame interval accounting mismatch")
            for k in ("underruns","extended","synthetic","governor"):
                require(0<=r[k+"0"]<=r[k+"1"],f"Invalid {k} counter")
                start=int(header[k]) if k in ("underruns","extended") else 0
                require(r[k+"0"]==(windows[-1][k+"1"] if windows else start),"Counter discontinuity")
            r["samples"]=s;windows.append(r)
        else:
            require(header is not None and end is None and bool(windows),"Invalid end")
            end={k:int(v) for k,v in r.items()}
    require(header and windows and end,"Incomplete 040 session (not a passing comparison)")
    require(end["valid"]==1 and end["frames"]==windows[-1]["last"] and end["windows"]==len(windows),"End accounting mismatch")
    for k in ("underruns","extended"):
        require(end[k]==windows[-1][k+"1"]+end["tail_"+k] and end["tail_"+k]>=0,"Tail accounting mismatch")
    return header,windows,end
def pct(v,p):
    q=sorted(v);return q[max(0,math.ceil(p*len(q))-1)]/1000
def measure(parsed,start,end):
    h,w,tail=parsed
    require(0<=start<end<=w[-1]["end_us"]/1000,"Selection outside session")
    rows=[r for r in w if r["start_us"]>=start*1000 and r["end_us"]<=end*1000]
    require(rows and rows[-1]["end_us"]-rows[0]["start_us"]>=8_000_000,"Need at least 8s of complete windows")
    s=[x for r in rows for x in r["samples"]];n=len(s);elapsed=(rows[-1]["end_us"]-rows[0]["start_us"])/1e6
    require(all(not(x[4]&8) and x[4]&16 for x in s),"Turbo or missing audio inside selected test")
    require(rows[-1]["synthetic1"]==rows[0]["synthetic0"],"Interpolation active inside selection")
    require(rows[-1]["governor1"]==rows[0]["governor0"],"Governor changed inside selection")
    cb={r["quantum"] for r in rows};require(len(cb)==1 and min(cb)>0,"Varying or absent callback quantum")
    skips=sum(bool(x[4]&1) for x in s)
    core=[x[0] for x in s];work=[x[0]+x[1] for x in s];interval=[x[3] for x in s]
    sums=lambda k:rows[-1][k+"1"]-rows[0][k+"0"]
    return {"elapsed_s":elapsed,"frames":n,"completed_fps":n/elapsed,"real_draw_fps":(n-skips)/elapsed,
            "core_median_ms":statistics.median(core)/1000,"present_p95_ms":pct([x[1] for x in s],.95),"paced_drain_median_ms":statistics.median(x[2] for x in s)/1000,"core_p95_ms":pct(core,.95),"core_p99_ms":pct(core,.99),
            "core_present_p95_ms":pct(work,.95),"core_present_p99_ms":pct(work,.99),
            "interval_p95_ms":pct(interval,.95),"interval_p99_ms":pct(interval,.99),
            "interval_over50_per_min":sum(x>50000 for x in interval)*60/elapsed,
            "interval_over100_per_min":sum(x>100000 for x in interval)*60/elapsed,
            "interval_over250":sum(x>250000 for x in interval),
            "underruns":sums("underruns"),"underruns_per_min":sums("underruns")*60/elapsed,
            "extended_s":sums("extended")/int(h["rate"]),
            "extended_s_per_min":sums("extended")/int(h["rate"])*60/elapsed,
            "skipped":skips,"skipped_fraction":skips/n,
            "recovery_frames":sum(bool(x[4]&4) for x in s),"queue_min_frames":min(r["queue_min"] for r in rows),
            "quantum":next(iter(cb)),"session_tail_underruns":tail["tail_underruns"],
            "window_start_ms":rows[0]["start_us"]/1000,"window_end_ms":rows[-1]["end_us"]/1000}
def compare(plan,base_dir):
    for field in ("device","workload","settings"):require(isinstance(plan[field],str) and bool(plan[field].strip()),f"Missing matched descriptor {field}")
    require(plan.get("same_checkpoint_and_input_sequence") is True and plan.get("no_lifecycle_or_state_actions") is True,
            "Need explicit matched conditions and no lifecycle/state actions")
    parsed={};meas={}
    for v in ("control","candidate"):
        leg=plan[v];parsed[v]=parse(base_dir/leg["log"])
        require(parsed[v][0]["variant"]==v,"Wrong variant")
        require(type(leg["thermal_start"]) is int and type(leg["thermal_end"]) is int and 0<=leg["thermal_start"]<=6 and 0<=leg["thermal_end"]<=6,"Thermal status missing")
        meas[v]=measure(parsed[v],leg["start_ms"],leg["end_ms"])
    a,b=parsed["control"][0],parsed["candidate"][0]
    require(a["pair"]==b["pair"] and a["rate"]==b["rate"] and a["driver"]==b["driver"],"Unmatched pair, audio rate or backend")
    require(plan["control"]["thermal_start"]==plan["candidate"]["thermal_start"] and plan["control"]["thermal_end"]==plan["candidate"]["thermal_end"],"Thermal readings differ")
    c,d=meas["control"],meas["candidate"]
    require(c["quantum"]==d["quantum"],"Different callback quanta")
    require(abs(c["elapsed_s"]-d["elapsed_s"])<=2.1,"Unequal selected durations")
    # Conservative first gate: real improvement in core p95, no meaningful tail or audio regression.
    # These are engineering thresholds, not proof of accuracy or subjective audio quality.
    checks={
      "core_p95_at_least_5pct_lower":d["core_p95_ms"]<=c["core_p95_ms"]*.95,
      "core_present_p99_not_worse_over_0_5ms":d["core_present_p99_ms"]<=c["core_present_p99_ms"]+.5,
      "cadence_p99_not_worse_over_1ms":d["interval_p99_ms"]<=c["interval_p99_ms"]+1,
      "completed_fps_no_regression_over_0_5":d["completed_fps"]>=c["completed_fps"]-.5,
      "real_draw_fps_no_regression_over_0_5":d["real_draw_fps"]>=c["real_draw_fps"]-.5,
      "long_gap_rate_no_regression":d["interval_over50_per_min"]<=c["interval_over50_per_min"]+1 and d["interval_over100_per_min"]<=c["interval_over100_per_min"]+1,
      "no_more_very_long_gaps":d["interval_over250"]<=c["interval_over250"],
      "audio_shortage_rate_no_regression":d["underruns_per_min"]<=c["underruns_per_min"],
      "audio_extension_rate_no_regression":d["extended_s_per_min"]<=c["extended_s_per_min"],
      "skip_fraction_no_regression":d["skipped_fraction"]<=c["skipped_fraction"]+.005,
    }
    return {"pair":a["pair"],"audio_driver":a["driver"],"conditions":"user declared; not independently confirmed","control":c,"candidate":d,
            "checks":checks,"decision":"PROMISING_ONE_PAIR" if all(checks.values()) else "HOLD",
            "limitation":"One matched pair is a screening result only; require repeated runs and visual/audio/save checks. Long gaps are not silently removed."}
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("plan",type=Path);a=p.parse_args()
    try:print(json.dumps(compare(json.loads(a.plan.read_text()),a.plan.resolve().parent),indent=2))
    except (ValueError,KeyError,TypeError,OSError) as e:p.exit(2,"UNQUALIFIED: "+str(e)+"\n")
