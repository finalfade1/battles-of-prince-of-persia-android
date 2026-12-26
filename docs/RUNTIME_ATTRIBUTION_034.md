# 034: real runtime frame-cost attribution

## Decision after 033 device test
Keep 030 as the preferred experimental generic renderer and the existing
027 audio recovery policy. 033 matrix matched the host exactly; pacing
improved modeled normal-frame intervals but incurred workload-dependent
audio/pause regressions. The synthetic measured-030 replay with continued
extra CPU yielded post skips 62/67/44/42 for control/cadence/display/both,
missing 899/1008/1039/899, mean settle 764.552/775.701/764.180/792.296 ms.
These are modeled, not gameplay measurements.

## Integration (developer's generic runner)
No game binaries, title data, guest instructions or game APKs are included.
On pristine generic sources apply the existing generic 027 runtime edit,
028 raster, 029 sync, 030 opaque, and optional 032 trace, in that order.
Then apply:

```sh
python3 tools/apply_nds_attribution_trace.py --runner-root /path/to/runner --native-root native
```

The 034 patch requires the 032 frontend anchors and 029 scanline fence.
Build the developer's runtime normally. Set the process environment
`NDS_PROFILE_ATTRIB=1` before launching. This automatically enables
`[mobile-recovery]`; it does not change rendering, clocking, audio,
guest state, skip policy, or save format. The environment variable must
be set within the developer's actual Android runtime process, not just
in a terminal on another machine. It cannot retrofit an already-installed
APK. It is opt-in, no title-specific code or data included.

## What it measures
At the existing scheduler frame boundary, snapshot the already-maintained
`NdsEmuProfile` counters twice and take the owner-thread CPU clock. This
is not total process CPU or renderer worker CPU. Aggregate raw differences
into three frame bands (<=16.7 ms, >16.7-25 ms, >25 ms, based on the
existing 60Hz/40Hz reference thresholds); scale sampled buckets once
per band by rounds/sampled rounds. Exact buckets already exclude clock
overhead in the base profiler. Do not rescale exact buckets or subtract
clock compensation twice. Invalid samples, decreases/resets and disabled
sampling are explicitly marked; one sample is technically valid but
insufficient for robust attribution. A large signed residual warns
about biased/noisy estimation and overlapping nested base scopes.

The owner-thread 3D fence slow-path records time for registered waits
(including mutex acquisition, request bookkeeping, recheck and wake).
No clock reads on ready rows, disabled telemetry uses no clock reads.
2D fence elapsed is the existing accumulated help+wait metric, a direct
non-draining owner-thread snapshot; the full profile getter drains the
worker pool and is deliberately not called by the new per-frame trace.
Both wait indicators are **non-additive** to the emu buckets, and 2D
help time is not pure off-CPU wait. Owner-thread wall minus CPU includes
blocking, scheduling, clock overhead, etc.; it is not a direct 3D wait.
CPU clock support/failure is explicit. Snapshots add small unmeasured
instrumentation cost, including CPU read and copying counters, which
must be checked in a real runtime build. No extra GPU profiling switch
or per-round timing reads are introduced by 034.

Each roughly one-second 032 recovery window prints up to three
`[mobile-attrib]` lines with the same end_frame. Each band includes
wall average/peak, CPU and off-CPU estimate, sampled rounds, GX stall
rounds, 2D/3D indicators, all existing 20 exclusive emu buckets,
attributed sum and signed residual. Bands without frames are omitted.
Large lifecycle interruptions and restarts must not be interpreted as
battle behavior; label battle time by observing gameplay rather than
inferring it from log spikes.

## Collect and analyze
A developer with an instrumented runtime should collect a short real
session, 10 seconds idle, one or more reproductions of an attack slowdown,
and 10 seconds after recovery. Export the runtime text log. For the
current pre-instrumented installed app, export the existing runtime log
instead; it is useful for corroboration but cannot isolate costs.
```sh
python3 tools/analyze_runtime_trace.py /path/to/runtime.log
```
The analyzer joins attribution to nearby recovery lines at the same end
frame, flags limited sampling or large attribution residual and does not
identify battle scenes from timing alone.

## Validation
Unit test uses actual generic profiler bucket metadata, real monotonic
owner CPU clock and real threaded scanline wait; synthetic counter
snapshots validate math/reset/disabled sampling. CI checks generic
frontend, gpu2d and actual raster source syntax, patch idempotence,
rejection of incompatible anchors, sanitizer checks, actual renderer
parity with the optional host wait instrumentation active. None is a
measurement of actual ARM9/ARM7 game workloads on the phone. The 034
production integration must be built and run by the runtime owner before
it yields that information.
