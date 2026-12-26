from analyze_baseline_trace import analyze
assert "No 035 diagnostic" in analyze("[mobile-audio] game_fps=38.88")
sample="""[mobile-attrib-session] diagnostic=035 variant=baseline
[mobile-attrib-context] end_frame=30 frames=1 core_p95_ms=24 gap_frames=0
[mobile-attrib] end_frame=30 band=over_budget frames=1 valid=1 sampled_valid=1 sampled=100 wall_avg_ms=24 residual_ms=1 exec_arm9_ms=15
[mobile-attrib-event] type=refill_begin id=1 frame=31 elapsed_ms=200
[mobile-attrib-event] type=refill_restart id=1 frame=41 elapsed_ms=400 pause_ms=200
[mobile-attrib-session] diagnostic=035 end_frame=45 unflushed_frames=15
[mobile-attrib-session] diagnostic=035 variant=baseline
[mobile-attrib-event] type=refill_begin id=1 frame=2 elapsed_ms=100
[mobile-attrib-event] type=refill_cancel id=1 frame=3 elapsed_ms=110 pause_ms=10 reason=menu_pause
"""
out=analyze(sample)
assert "quality=usable" in out and "max_ms=200.0" in out
assert "Session 2: 0 windows" in out and "end=missing" in out
assert "Verified complete refill pauses: 0" in out
assert "quality=limited" in analyze(sample.replace("gap_frames=0","gap_frames=1"))
assert "quality=limited" in analyze(sample.replace("frames=1 core","frames=2 core"))
print("PASS: log session boundaries, band joins, gap rejection, refill pairing, missing-diagnostic reports")
