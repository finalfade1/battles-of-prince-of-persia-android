# Runtime audit — v0.2.6 through 036

## Scope and decisions

This review reconciles the existing repository branches, recorded host tests,
physical ARM64 synthetic diagnostics, runtime log and system-trace findings.
It does not reconstruct guest code or data, build a game, or produce a game APK.
The audit and tests operate on the generic runner and synthetic inputs only.

| Phase | What was established | Decision |
| --- | --- | --- |
| 0.2.3 and earlier | Original baseline controls, size presets, quick-save slot 1, five-bit display conversion; historical host/package checks | Preserve; not variables in the renderer experiment |
| 024 | Inline 2D, larger overlap/shorter refill; synthetic queue shortages reduced but actual listening regressed (warbling) | Rejected as a bundle; cannot isolate inline 2D independently |
| 025 | Natural direct-copy and restored Classic overlap, earlier queue recovery, threaded 2D | Preserved in 026 |
| 026 | Classic default when no preference exists; Natural selectable; snapshot and live cartridge backup/import; fresh host audio and save tests; signed package record | Stable base; preserve existing settings, save identity and files |
| 027 | Schedule parity, classic overlap code optimization, moderate draw-relief change after fast frames, expanded telemetry | Promote schedule only. Exact overlap optimization and draw policy remain distinct experiments |
| 028 | Exact Z setup and conditional interpolation work; host and ARM64 parity and substantial heavy-path improvement | Include |
| 029 | Demand-driven scanline readiness; deterministic corrected fixture parity, live-row tests, multiwaiter stress; ARM64 notification reduction | Include; do not equate 3D scanline notifications with all SDL wakeups |
| 030 | Exact opaque interior fast path, broad parity and physical synthetic speedups with some tail regressions | Include; watch tail latency |
| 031 | Exact texture reuse; parity passes but actual device common-path and threaded tail regressions | Exclude |
| 032 | Burst sequences; same generic renderer A/B; virtual audio recovery and optional telemetry | Evidence only; no policy change |
| 033 | Factorial pacing/display replay, sample conservation; three policy variants regress aggregate missing samples and paused time | Evidence only; no promotion |
| 034 | Optimized-runtime attribution; CI 52021783413 succeeded | Optional instrumentation, not an optimization; no verified real-play attribution result |
| 035 | Pristine-baseline attribution, diverged directly from 026. CI 52024688023 succeeded | Independent control-only instrumentation, not a successor renderer and not compatible as-is with 029/030 |
| 036 | Exact 026-to-030 renderer-only integration, no changes to original frontend/audio/save or Android files | Candidate, not an activated or packaged release |

Evidence sources: [026 review](https://github.com/finalfade1/battles-of-prince-of-persia-android/blob/fix/classic-save-backups-026/REVIEW.md),
[026 host tests](https://github.com/finalfade1/battles-of-prince-of-persia-android/blob/fix/classic-save-backups-026/validation/v0.2.6/host-tests.txt),
[027](https://github.com/finalfade1/battles-of-prince-of-persia-android/blob/perf/runtime-027-candidate/docs/RUNTIME_PERFORMANCE_CANDIDATE.md),
[028](https://github.com/finalfade1/battles-of-prince-of-persia-android/blob/perf/runtime-028-candidate/docs/RUNTIME_RASTER_CANDIDATE_028.md),
[029](https://github.com/finalfade1/battles-of-prince-of-persia-android/blob/perf/runtime-029-candidate/docs/RUNTIME_SYNC_CANDIDATE_029.md),
[030](https://github.com/finalfade1/battles-of-prince-of-persia-android/blob/perf/runtime-030-candidate/docs/RUNTIME_OPAQUE_CANDIDATE_030.md),
[031](https://github.com/finalfade1/battles-of-prince-of-persia-android/blob/perf/runtime-031-candidate/docs/RUNTIME_TEXTURE_CANDIDATE_031.md),
[032](https://github.com/finalfade1/battles-of-prince-of-persia-android/blob/perf/runtime-032-diagnostics/docs/RUNTIME_RECOVERY_DIAGNOSTIC_032.md),
[033](https://github.com/finalfade1/battles-of-prince-of-persia-android/blob/perf/runtime-033-pacing-lab/docs/RUNTIME_PACING_DIAGNOSTIC_033.md),
[034](https://github.com/finalfade1/battles-of-prince-of-persia-android/blob/perf/runtime-034-attribution/docs/RUNTIME_ATTRIBUTION_034.md),
[035](https://github.com/finalfade1/battles-of-prince-of-persia-android/blob/perf/runtime-035-baseline-attribution/docs/RUNTIME_BASELINE_ATTRIBUTION_035.md).

The 026 host audio validation records 8,000/8,000 Natural blocks and
4,000/4,000 Classic blocks (including 1,377 overlap blocks) matching their
respective references. Snapshot export/import, rejection of invalid snapshots,
both simulated CPUs restored, slot replacement, and backup I/O passed. The
026 packaging record has the prior signer and runtime ID; device test remains
pending in that record. 036 does not generate or modify an installed binary.

## What the device evidence can establish

The original device-runtime windows put median emulation time much closer to
the 16.7-ms frame budget than median presentation time. The separate system
trace found the main thread on CPU during nearly the entirety of long swap
gaps. Display/GPU waits are not the primary observed bottleneck. This does
not distinguish expensive native work from busy spinning, nor attribute the
time to a specific CPU, rasterizer or fence. Scheduler wake activity was
substantial, including two SDL worker threads. The 029 renderer fence is a
different synchronization mechanism; its lab notification count is not a
measurement of those exact worker threads. 024 changed both audio policy
and 2D threading; its listening regression does not identify whether inline
2D helped or hurt the actual runtime. No thermal throttling conclusion
follows from the system trace. Do not join unrelated runtime log and
system-trace timestamps or treat swap count as guest FPS.

The physical 032 heavy burst medians for 027 versus 030 were
24.686 -> 12.393, 24.887 -> 14.217, 35.482 -> 16.493, and
35.411 -> 16.803 ms. This is synthetic renderer time, not end-to-end game
FPS. Jump repetition 2 p95 regressed 35.284 -> 42.819 ms. The 033
model estimates queue recovery, not actual sound; it was useful for
rejecting all three unqualified policy promotions. The existing 027 policy
used as the 033 reference is **not** identical to the untouched 026
frontend. 036 retains 026 by design. The 027 exact overlap change may be
considered separately if profiling warrants it, after proving identical
output, consumption and state against 026 in the new integration.

## Missing comparison closed by this audit

The cumulative 033 regression lab had compared 027 vs 030. The new
`tools/test_nds_renderer_036_direct.py` builds the same pinned 033 synthetic
fixtures, comparing pristine archived 026 directly against the output of the
actual 036 installer. This catches a composition error that could otherwise
pass either isolated optimizer tests or a 027-controlled comparison.
The tool refuses non-026 references, pins each original generic lab input,
validates integrated renderer/header SHA-256 values, and leaves source trees
untouched. It needs only a generic unpacked runner and the generic lab files
from 033, commit ea4fa9c1e3fbbc16fd38c649a5b34d53a95c6352.

```sh
python3 tools/test_nds_renderer_036_direct.py \
  --runner-root /path/to/pristine/generic/runner \
  --lab-source-root /path/to/generic/033/lab/source --trials 2
```

The host harness compares color, attributes and depth across both layers
with threaded jump and streaming consumers; it also runs the independent
96-generation/3072-request fence test. Test-only accessors are not in the
production-shaped installed renderer. The original virtual pacing tests
are still emitted but retain the **027** policy reference; they are not a
measurement of 026 audio. See the adjacent direct-parity validation report.
Host timing is informational only, not a physical-device speed claim.

## Remaining risk / next action

1. 036 is opt-in source tooling rather than an automatic build hook. An ordinary
   026 build does **not** activate it. On a developer-owned generic unpacked
   runner, explicitly apply 036 then use `--check` before evaluating it. Do
   not combine 034/035, 031, a new pacing policy, changes to 2D threading, or
   027's frontend/audio edits with the first A/B.
2. Reuse already gathered system-trace/lab evidence. For an owner-maintained
   runtime with the renderer-only change, compare the same workload, same
   audio/display settings, same save/checkpoint and similar thermal state.
   A/B actual emulated FPS and display cadence separately, core and
   presentation timing, long-gap count/p95/p99, audio underruns/refill and
   audible quality. Keep baseline, signer/app identity and backups intact.
3. Verify physical save import/restore, slot preservation, original display
   presets and fold/resume behavior before considering a production release.
   Host and synthetic results alone do not establish those interactions.
4. If long tail latency persists, use matched optional attribution on each
   respective renderer, with instrumentation on/off controls. Distinguish
   main CPU from 2D worker/help synchronization, guest CPU and raster work.
   Existing trace has no native function samples; a claim that a particular
   function causes the battle slowdown would be premature.

No need to rerun 027–033 as separate diagnostic apps. No claim that all
battle lag is fixed, no title APK built, and no release or main branch
modified.
