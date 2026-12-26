# NDS runtime recovery diagnostic 032

## Device evidence and baseline

On the Motorola Razr Fold (Android 17), candidate 031 passed 4,128 renderer
frame pairs, 1,281,097,728 color/attribute/depth words, 11,940 live rows,
3,072 scanline requests and 1,032,192 exact texture shader samples across
seven formats. The 031 cache improved synthetic magnified texturing
(22.240 -> 19.339 ms inline median) but regressed common paths (textured
effects 2.478 -> 2.647 ms, visible Z layers 10.193 -> 10.686 ms), and
threaded-stream dense textured blend p95 rose 13.597 -> 26.274 ms.
Keep 030 as the preferred experimental renderer until real workload
profiling justifies 031; do not promote 031 on a parity result alone.

## Standalone diagnostic

The Android lab uses the actual generic software renderer: 027 control
against cumulative 030 (031 excluded). Two repetitions each of jump and
stream scanline consumption, 30 light + 90 heavy + 90 post-light frames.
The burst cycles dense overlap, visible depth layers, textured blend and
magnified texture; post-light alternates light and sparse fixtures.
Compare color, attributes and depth in both layers; report wall and
renderer thread CPU timing by phase. No game or title data.

The virtual-time audio model uses the unchanged 027 audio policy with
synthetic callbacks, 547 samples per frame, 32728 Hz, 1024 sample callback
quantum, 5 ms non-renderer cost, and 1.8 ms presentation (0.1 ms skipped).
An additional replay injects 15 ms core load into the first 30 post-burst
frames. Report refill, restart, queue minimum, draw skips, frame intervals,
and time to six consecutive playback-active unskipped frames whose
modeled core + presentation fits 16.7 ms. This last measure is headroom,
not actual display cadence. These are modeled outcomes, not measurements of
the Android audio device, entire runtime, real gameplay, or a real battle.

## Optional production profiling

For developers with the generic 027 frontend integration, apply
`tools/apply_nds_recovery_trace.py --runner-root PATH --native-root native`.
It is a fail-closed, idempotent source edit. Enable using the environment
variable `NDS_PROFILE_RECOVERY=1` before launching the runtime (environment
must be set in the actual process; this lab does not set it for another app).

The fixed-size main-thread window emits one `[mobile-recovery]` line
roughly every second or 120 frames, with core, pre-present, presentation,
audio drain, residual work, frame interval, over-budget and long-gap
counts, displayed/skipped frames, fast-core skips, queue minimum/end,
underruns, refill and restart flags. Drain includes pacing waits; core
includes scheduler and renderer dependencies, not standalone CPU work.
Queue readings are snapshots, not an audio callback minimum. The initial
window may include startup; it should not be treated as a battle sample.
No change to guest timing, renderer selection, audio policy, or saves.
Host syntax and unit validation do not prove Android integration.

Collect consecutive windows around an actual battle on a future
instrumented runtime. Correlate expensive core, presentation, pacing,
and recovery events. Avoid changing reserve targets or skipping rules
before observing their actual contribution.
