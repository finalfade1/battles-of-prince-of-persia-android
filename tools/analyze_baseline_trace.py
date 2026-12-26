#!/usr/bin/env python3
"""Summarize 035 real-session logs; never infer that a slow window is an attack."""
import argparse
import math
import re
from pathlib import Path

def number(row,key):
    try:
        x=float(row[key])
        return x if math.isfinite(x) else None
    except (KeyError,ValueError,TypeError):return None

def analyze(text):
    sessions=[]; current=None
    for i,line in enumerate(text.splitlines(),1):
        m=re.search(r"\[(mobile-attrib-session|mobile-attrib-context|mobile-attrib-event|mobile-attrib)\]\s+(.*)",line)
        if not m:continue
        row=dict(re.findall(r"([A-Za-z0-9_]+)=([^\s]+)",m[2]));row["line"]=i
        tag=m[1]
        if tag=="mobile-attrib-session" and "variant" in row:
            current={"header":row,"windows":[],"bands":[],"events":[],"end":None};sessions.append(current)
        elif current is not None:
            if tag=="mobile-attrib-context":current["windows"].append(row)
            elif tag=="mobile-attrib":current["bands"].append(row)
            elif tag=="mobile-attrib-event":current["events"].append(row)
            elif tag=="mobile-attrib-session" and "end_frame" in row:
                current["end"]=row;current=None
    if not sessions:
        return "No 035 diagnostic session header. No subsystem attribution can be inferred from this log."
    out=["035 real runtime trace (no automatically inferred attack labels)"]
    for index,s in enumerate(sessions,1):
        out.append(f"Session {index}: {len(s['windows'])} windows, {len(s['bands'])} bands, {len(s['events'])} events; end={'present' if s['end'] else 'missing'}")
        # Never rank a window containing lifecycle/long gaps as a proven battle.
        for r in sorted(s["windows"],key=lambda r:number(r,"core_p95_ms") or 0,reverse=True)[:15]:
            frame=r.get("end_frame")
            match=[b for b in s["bands"] if b.get("end_frame")==frame and 0<b["line"]-r["line"]<=5]
            agree=sum(number(b,"frames") or 0 for b in match)==number(r,"frames")
            out.append("  "+f"line={r['line']} frame={frame} context="+
                " ".join(f"{k}={r.get(k,'NA')}" for k in (
                "elapsed_ms","frames","core_p95_ms","interval_p95_ms","present_p95_ms","prefeed_p95_ms","postdraw_drain_p95_ms",
                "skipped","underruns","extended","queue_min_endframe_ms","recovery_frames","gap_frames","counts_valid"))+
                f" band_frame_count_match={int(agree)}")
            for b in match:
                wall=number(b,"wall_avg_ms");res=number(b,"residual_ms")
                quality=(agree and number(b,"sampled_valid")==1 and number(b,"frames")==number(b,"valid")
                        and (number(b,"sampled") or 0)>=30 and res is not None and wall is not None
                        and abs(res)<=max(1,wall*.2) and number(r,"gap_frames")==0)
                keys=("exec_arm9_ms","exec_arm7_ms","geometry_ms","raster2d_ms","gpu3d_frame_ms","spu_ms",
                      "sched_other_ms","tier3_arm9_ms","tier3_arm7_ms","dma_arm9_ms","dma_arm7_ms","next_event_ms","ctx_switch_ms")
                ranking=sorted(((number(b,k),k) for k in keys if number(b,k) is not None),reverse=True)[:3] if quality else []
                out.append(f"    {b.get('band')} wall={wall} cpu={b.get('cpu_avg_ms')} offcpu_est={b.get('noncpu_avg_ms')}"
                    f" scanline_wait={b.get('fence3d_path_ms')} render_done={b.get('render_done3d_ms')} 2d_help_wait={b.get('fence2d_help_wait_ms')}"
                    f" residual={res} quality={'usable' if quality else 'limited'} top_exclusive_buckets={ranking}")
        opened={};complete=[]
        for e in s["events"]:
            typ=e.get("type");id=e.get("id")
            if typ=="refill_begin":opened[id]=e
            elif typ in ("refill_restart","refill_cancel","refill_superseded"):
                start=opened.pop(id,None)
                dt=number(e,"pause_ms");a=number(start or {},"elapsed_ms");b=number(e,"elapsed_ms")
                if typ=="refill_restart" and a is not None and b is not None and dt is not None and dt>=0 and abs(b-a-dt)<=.01:
                    complete.append(dt)
                out.append(f"  event={typ} id={id} frame={e.get('frame')} pause_ms={e.get('pause_ms','NA')} reason={e.get('reason','NA')} begin_matched={int(start is not None)}")
        out.append(f"  Verified complete refill pauses: {len(complete)}; max_ms={max(complete) if complete else 'NA'}; unfinished={len(opened)}")
    return "\n".join(out)
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("log",type=Path);args=p.parse_args()
    print(analyze(args.log.read_text(errors="replace")))
