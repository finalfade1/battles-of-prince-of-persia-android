#!/usr/bin/env python3
"""Analyze user-exported mobile runtime text logs; never label a battle by inference."""
import argparse
import math
import re
import statistics
from pathlib import Path

def parse(text):
    tags={name:[] for name in ("mobile-audio","mobile-perf","mobile-recovery","mobile-attrib")}
    for i,l in enumerate(text.splitlines(),1):
        m=re.search(r"\[(mobile-audio|mobile-perf|mobile-recovery|mobile-attrib)\]\s+(.*)",l)
        if not m:continue
        vals=dict(re.findall(r"([A-Za-z0-9_]+)=([^\s]+)",m[2]))
        if not vals:continue
        vals["line"]=i
        if m[1]=="mobile-audio" and "game_fps" not in vals:continue
        if m[1]=="mobile-attrib" and "end_frame" not in vals:continue
        tags[m[1]].append(vals)
    return tags

def num(row,key):
    try:
        x=float(row[key]);return x if math.isfinite(x) else None
    except (KeyError,ValueError,TypeError):return None

def summarize(text):
    tags=parse(text);audio=tags["mobile-audio"];attrib=tags["mobile-attrib"];rec=tags["mobile-recovery"]
    out=["Runtime trace summary (no automatic battle labels)"]
    out.append("Rows: "+", ".join(f"{k}={len(v)}" for k,v in tags.items()))
    if audio:
        fps=[num(r,"game_fps") for r in audio if num(r,"game_fps") is not None]
        if fps:
            out.append(f"Gameplay FPS windows: min={min(fps):.2f}, median={statistics.median(fps):.2f}, max={max(fps):.2f}; count below 50={sum(x<50 for x in fps)}")
        low=[r for r in audio if num(r,"game_fps") is not None and num(r,"game_fps")<50]
        out.append(f"Slow windows (<50 FPS): {len(low)}; core >16.7 ms: {sum((num(r,'emu_ms') or 0)>16.7 for r in low)}; playback stopped: {sum(num(r,'playing')==0 for r in low)}")
        pulls=sorted({int(num(r,"callback_frames")) for r in audio if num(r,"callback_frames") is not None})
        out.append(f"Observed callback sizes: {pulls}")
        out.append("Worst FPS windows (line, FPS, core/present ms, queue ms, active):")
        for r in sorted(low,key=lambda r:num(r,"game_fps"))[:8]:
            out.append("  "+str(r["line"])+" "+", ".join(f"{k}={r.get(k,'NA')}" for k in ["game_fps","emu_ms","present_ms","queued_ms","playing"]))
    # Match recovery records by frame AND file proximity. Logs can contain
    # multiple sessions; same frame alone is not a unique identity.
    if attrib:
        out.append("Slow core attribution (owner CPU time, wall attribution and wait indicators; non-additive):")
        slow=[r for r in attrib if r.get("band") in ("over_budget","over_25ms")]
        slow.sort(key=lambda r:num(r,"wall_avg_ms") or 0,reverse=True)
        for r in slow[:12]:
            frame=r.get("end_frame");near=[a for a in rec if a.get("end_frame")==frame and 0<r["line"]-a["line"]<=5]
            a=max(near,key=lambda a:a["line"]) if near else {}
            full=num(r,"sampled_valid")==1 and num(r,"valid")==num(r,"frames") and (num(r,"sampled") or 0)>=30
            residual=num(r,"residual_ms");wall=num(r,"wall_avg_ms")
            credible=full and residual is not None and wall is not None and abs(residual)<=max(1.0,wall*.20)
            keys=("exec_arm9_ms","exec_arm7_ms","geometry_ms","raster2d_ms","gpu3d_frame_ms","spu_ms","sched_other_ms","tier3_arm9_ms","tier3_arm7_ms","dma_arm9_ms","dma_arm7_ms","next_event_ms","ctx_switch_ms")
            vals=[(num(r,k),k) for k in keys if num(r,k) is not None]
            top=sorted(vals,reverse=True)[:3] if credible else []
            out.append(f"  line={r['line']} frame={frame} band={r.get('band')} wall={r.get('wall_avg_ms')} cpu={r.get('cpu_avg_ms')} residual={r.get('residual_ms')} sample_quality={'usable' if credible else 'limited'} top={top}")
            out.append(f"    fence3d_path_ms={r.get('fence3d_path_ms','NA')} fence2d_help_wait_ms={r.get('fence2d_help_wait_ms','NA')} recovery_underruns={a.get('underruns','NA')} recovery_skipped={a.get('skipped','NA')}")
    else:
        out.append("No [mobile-attrib] rows: cannot isolate ARM9/ARM7, scheduler, or renderer waits from this log.")
    return "\n".join(out)

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("log",type=Path);a=p.parse_args()
    print(summarize(a.log.read_text(errors="replace")))
