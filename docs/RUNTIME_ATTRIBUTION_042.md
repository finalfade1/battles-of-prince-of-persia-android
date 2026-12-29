# 042: explain 041's variable mid-tail before changing runtime policy

041 completed (run 52419789610, report artifact 18102961241, SHA256
43b54b4b33c95ee7c92eb9c5512c5c26bb4a8e00a2b2c3b4d24888ddbcbe8261).
The 040 pair is preserved: exact source/flags, no title banks, same guest
cycles/state, both framebuffer hashes and diagnostic PCM at 5 checkpoints,
same final image in all 8 sessions. No audio underruns, extensions, or skipped
draws in the 6 instrumented paired runs (host SDL dummy audio/video).

The **predeclared 041 decision remains HOLD**: heavy p95 improved 17.1% and
9.1%, but regressed 16.5% in pair 3. Heavy p99 was lower in all three:
9.764→8.060, 9.707→8.084, 9.669→8.198 ms. The raw 421-frame heavy-phase
counts over 7 ms were control 42/23/22, candidate 69/10/88; over 9 ms were
control 29/13/15, candidate 2/0/0. No frame index exceeded 7 ms in every
run of either variant. This is a shorter but variably frequent shoulder,
not proven identical-scene stalls, nor proof of scheduler causation.

The previous Android Perfetto trace gave main CPU residency but lacked
leaf attribution (034), and 041 had only aggregate core wall time.
Existing host function sampler in this archived runtime is Windows/x64
only, and GPU2D profile snapshots drain the pool, so those are unsuitable
for this Linux phase experiment. Reuse the exact 041 independent fixture
and runtime configuration; compile only two generic variants with the
same default-off POSIX trace code, plus the matching wait hooks in their
respective renderer implementation. No title data, title execution,
production game APK, audio tuning, renderer policy change or release.

## New evidence, not a repeated parity sweep

- For frontend core scope measure monotonic wall and calling thread CPU.
- When a row actually enters the slow readiness path, count/time that
  scope (control semaphore loop or candidate fence registration/wait).
- Time 3D frame barrier and 2D slow drain (including main help work; off CPU
  time in scope is not necessarily pure wait). No profile call that forces
  a drain. Attribute off-CPU time to non-overlapping scopes and report
  residual; do not infer host scheduling from the residual alone.
- 3D worker records its own monotonic wall and CPU spans after wake and
  before posting completion; fixed immutable records, one producer.
  Align by overlap of real wall intervals, not guessed frame generation
  or CPU fractions. Worker CPU reported for completed spans separately.
- 042 trace off for one reference run each (040 observer unchanged); on
  for two alternating pairs. Require exact 041 fixture hash and final
  image, same 040 measurement accounting and callback quantum. Require
  complete bounded trace, monotonic clocks, time reconciliation, and
  matching 040 core span. Observer effects can still vary with host load;
  report per-variant off/on differences, not as exact overhead.
- Heavy interior frames 270..690. Descriptive under-7 ms, 7–8 ms, >=8 ms
  groups selected from 041's already observed distributions, keep all
  groups. Require at least 20 normal/slow samples to report slow-minus-
  normal mean. No claim of causal attribution from an unpopulated cohort.
  Compare CPU, measured off-CPU scopes, residual off-CPU, and worker overlap.
  If an identified scope dominates repeatable extra wall time, target that
  scope only in the next experiment. If the profiled condition does not
  reproduce the shoulder or changes the workload, remain HOLD.

This is **diagnostic only**. It does not re-run or revise 041's acceptance
criterion. Any future promotion must separately pass the original gates
and have a fair real Android comparison on matched execution architecture.
No Android installation needed.
