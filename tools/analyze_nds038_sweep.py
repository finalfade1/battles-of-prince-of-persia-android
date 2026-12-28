#!/usr/bin/env python3
"""Validate a physical 038 report and separate actual phase measurements.

Intervals are assigned only when their entire guest-cycle window is well
inside a phase. No frame-level p95/p99 is inferred from 1-second averages.
"""
import argparse,json,math,re,statistics,zipfile
from pathlib import Path
FRAME_CYCLES=1120380
PHASE_LEN=240
PHASES=("control","1000","2400","3200","6500 ceiling","alternating 1000/6500 ceiling","recovery 2400","recovery control")
GUARD=2
def summarize(path,expected_rom_sha1):
    with zipfile.ZipFile(path) as z:
        if z.testzip() is not None: raise ValueError("Damaged report")
        names=z.namelist()
        js=[n for n in names if n.startswith("diagnostics/performance-") and n.endswith(".jsonl")]
        if len(js)!=1 or "phase_plan.txt" not in names:raise ValueError("Not a single 038 sweep")
        lines=[json.loads(line) for line in z.read(js[0]).splitlines() if line]
        log=z.read("runtime.log").decode("utf-8")
        timeline=z.read("timeline.txt").decode("utf-8")
    session=[r for r in lines if r.get("kind")=="session"]
    if len(session)!=1 or session[0].get("rom_sha1")!=expected_rom_sha1:
        raise ValueError("Wrong stress fixture identity")
    if not session[0].get("build_id","").endswith("-generic037") or "[lab] linked renderer=036-renderer-030" not in log:
        raise ValueError("Wrong runtime / renderer identity")
    perf=[r for r in lines if r.get("kind")=="perf"]
    tail=[r for r in lines if r.get("kind")=="audio_final"]
    totals=re.search(r"\[sdl\] soak: frames=(\d+) seconds=([\d.]+) fps=([\d.]+).*?queue_errors=(\d+) underruns=(\d+)",log)
    if not totals:raise ValueError("Native soak verdict missing")
    total_frames,seconds,overall_fps,queue_errors,native_underruns=map(float,totals.groups())
    counts=sum(int(r["underruns_delta"]) for r in perf)+sum(int(r["underruns_delta"]) for r in tail)
    reconcile=len(tail)==1 and tail[0].get("counter_monotonic") is True and counts==native_underruns==tail[0].get("underruns_total")
    complete=total_frames==1980 and "INCOMPLETE:" not in timeline and "[lab] runtime_exit=0" in log
    buckets=[[] for _ in PHASES];excluded=0;last=None
    for r in perf:
        end=int(r["cycles"]["arm9"])/FRAME_CYCLES;frames=int(r["frame_delta"]);start=end-frames
        if last is not None and abs(start-last)>GUARD:
            raise ValueError("Guest-cycle discontinuity (a deliberate load invalidates a sweep)")
        last=end
        if abs(end-int(r["frames"]))>GUARD: raise ValueError("Cycle/presentation alignment failed")
        if not math.isfinite(r["fps"]) or r["fps"]<=0 or frames<=0:
            excluded+=1;continue
        phase=min(int(end)//PHASE_LEN,7)
        lower=phase*PHASE_LEN+GUARD
        upper=(phase+1)*PHASE_LEN-GUARD if phase<7 else 1980
        if start<lower or end>upper:
            excluded+=1;continue
        buckets[phase].append(r)
    out=[]
    for phase,rows in enumerate(buckets):
        if not rows:out.append({"phase":phase,"work":PHASES[phase],"samples":0});continue
        frames=sum(r["frame_delta"] for r in rows)
        def mean(key): return sum(r["frame_delta"]*r["ms_per_frame"][key] for r in rows)/frames
        out.append({"phase":phase,"work":PHASES[phase],"samples":len(rows),"frames":frames,
          "median_interval_fps":round(statistics.median(r["fps"] for r in rows),3),
          "weighted_fps":round(frames/sum(r["frame_delta"]/r["fps"] for r in rows),3),
          "emu_ms":round(mean("emu"),3),"present_ms":round(mean("present"),3),
          "combined_ms":round(mean("emu")+mean("present"),3),
          "underruns_sampled":sum(r["underruns_delta"] for r in rows)})
    return {"complete":complete,"total_presentations":int(total_frames),"seconds":seconds,
        "overall_fps":overall_fps,"native_underruns":int(native_underruns),"queue_errors":int(queue_errors),
        "underrun_accounting_pass":reconcile,"phase_intervals_excluded":excluded,
        "phases":out,"note":"Excluded intervals and final tail still count in total; per-phase underrun attribution is approximate. Per-interval FPS and weighted phase mean, not per-frame percentiles."}
if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("report",type=Path);p.add_argument("--expected-rom-sha1",required=True);a=p.parse_args()
    print(json.dumps(summarize(a.report,a.expected_rom_sha1),indent=2))
