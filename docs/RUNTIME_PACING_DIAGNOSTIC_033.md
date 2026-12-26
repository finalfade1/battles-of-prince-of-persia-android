# 033: isolate frame pacing and display recovery
Device 032 results (Razr Fold Android 17): 840 actual renderer frame pairs,
247,726,080 buffer words, digest 8903e3508e85ee47. Thermal 0 -> 0.
Heavy burst median 027 -> 030: 24.686 -> 12.393, 24.887 -> 14.217,
35.482 -> 16.493, 35.411 -> 16.803 ms. Tail latency remains, e.g.
jump 2 p95 35.284 -> 42.819 ms. 030 is the renderer reference, excluding 031.

The 032 virtual model recovers after pure graphics in 46-57 ms on 030;
with extra 15 ms synthetic CPU for the first 30 post-burst frames,
it needs 711-747 ms. Modeled post-burst display skips under extra load:
027 = 12; 030 = 60. This is NOT actual game behavior or hardware audio.

033 keeps the same renderer A/B and exact parity test. In each measured
030 trace we replay the same times under four policies (factorial):
- 027-policy: existing reserve, refill, restart and bounded display skip
  logic. The model now uses 1 ms idealized polling, variable callback
  quantum/jitter and exact sample conservation; therefore 032 modeled
  results are not a direct timing control.
- cadence-only: pace toward 547/32728 s frame interval while at/above
  steady reserve, never intentionally pace for cadence during refill.
  Allow one callback of high-water slack (increased queue latency possible).
- display-only: preserve fast draws if paused or at least two pulls
  remain, bound moderate-reserve skips to one consecutive skip, maintain
  legacy protection at critical reserve and absolute max two skips.
- cadence+display: both experiments. Neither reserve growth nor restart
  thresholds are changed. No guest timing or sample generation changes.

Same measured 030 trace for all four policies, two recovery loads for each
trace. 128 deterministic scenarios per policy: 4 core severities, two
recovery loads, 4 callback sizes (1024/2048/4096/8192), two draw costs
(1.8/5 ms), fixed or paired +/-12.5% callback jitter. 8192 is stress, not
a claim about the physical device. The model has fixed sample production,
synthetic callbacks, fixed draw costs and idealized timer polls. It does
not open an audio device, measure its latency, execute guest code, or
simulate actual Android scheduler contention and lifecycle. The matrix
reports aggregate and per-quantum outputs; don't compare only totals:
cases_more_missing/post_missing/post_pause/post_skips expose regressions.
Missing counts sample frames (per channel), pause time is virtual playback
hold; queue min includes callback consumption, max is frame-end snapshot.
Settle = six consecutive playback-active unskipped headroom frames without
an underrun. This does not guarantee actual display cadence.

Unit/stress checks cover forced stalls, stable operation, conservation of
produced/consumed/queued samples, callback request conservation, capacity,
and max consecutive skips. The model may remain paused at trace end;
this is a result, not a correctness violation. No production policy or
game APK changes. Do not promote based on cadence metrics alone: require
real-runtime measurements and no new audio loss or playback pause.
