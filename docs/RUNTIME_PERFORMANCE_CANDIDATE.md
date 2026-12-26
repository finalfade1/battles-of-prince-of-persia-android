# NDS runtime performance candidate

This is an experimental, general-purpose runtime change, based on the
0.2.6 development snapshot. It does not change guest game code, assets,
save-state serialization, input handling, or the default audio mode. No
Android package or release has been produced.

## What changed

1. Software 3D polygon dispatch: build start/stop events for the existing
   scanline visibility rule. Visit only active polygons in the existing order.
   Keep the original linear traversal for tiny or dense lists, and leave the
   rasterizer, per-polygon interpolators, shadow masks and final scanline pass
   unchanged. The host-only index never enters guest save state.
2. Post-load display recovery: after six frames with core time under 14 ms,
   and at least two complete audio pulls, limit moderate-reserve draw relief
   to one omission per four frames rather than two per three. When the
   producer remains slow or fewer than two pulls are queued, retain the
   existing two-of-three limit. This does not increase the audio target,
   change synthesis, override emergency recovery, or alter guest speed.
3. Classic audio overlap: remove repeatedly computed ring modulo from the
   overlap search by using a contiguous source window; copy only the rare
   wrapped portion into a bounded stack buffer. Reference tests verify the
   exact stereo output, consumed samples, and credit state. Natural bypass
   and audio mode switching are unchanged.
4. One-second runtime diagnostics: identify average and peak emulation time,
   count over-budget and >25 ms frames, count presentation attempts and
   omissions, record average/peak 3D polygon counts, and report measured
   ARM9, ARM7, geometry, 2D raster, 3D boundary, SPU, and 2D fence costs. The
   existing sampled profile counters are scaled by interval round counts.
   GPU/fence buckets can overlap; they must not be summed as independent
   costs. A long wall-time interval is marked with gap=1, not automatically
   classified as a graphics slowdown. Zero samples or reset counters do not
   establish that a subsystem was idle.

## Run standalone host regressions

```sh
bash tools/test_nds_runtime_perf.sh
```

These tests use only synthetic spans, sample arrays, frame counters and queue
traces. The benchmark is for isolated algorithm work on the test host, not a
measurement of actual game FPS or Android end-to-end speed.

The generic source integration is opt-in. On an unpacked runner, explicitly
apply:

```sh
python3 tools/apply_nds_runtime_perf.py --runner-root vendor/ndsrecomp/runner --native-root native
```

The existing unpack helper recognizes NDS_RUNTIME_PERF=1 to invoke the
same generic source integration. The script requires all expected anchors
before changing any file, refuses a conflicting schedule header, and is
idempotent. To compare baseline versus candidate, use separate freshly
unpacked source directories; setting the flag back to zero does not undo an
already applied source change.

The exact compressed 0.2.6 archive could not be fetched via the connector,
so initial integration and syntax checks used an earlier saved generic
runner source. GitHub Actions run 51980634560 subsequently extracted the
actual archived generic runtime at the candidate commit, applied all three
source edits, confirmed idempotence and passed the generic renderer and SDL2
frontend syntax checks. The standalone headers and baseline audio tests
are from the 0.2.6 snapshot. The patch is not intended to be forced past
anchor failures. A full Android build, graphics pixel parity and device FPS
test are still pending.

## Device acceptance plan

Use an independently supplied repeatable workload containing sparse and
dense animated geometry, a 2D-only scene, and transitions back to light work.
Run identical baseline/candidate workloads, ideally 3x per configuration,
with Classic mode held constant. Collect the one-second mobile-perf output
and existing five-second audio output. Compare the attack-like workload and
the subsequent recovery separately: peak and median emulation frame times,
real presentation attempts, missed frame budgets, underruns, queue recovery,
skipped draws and thermal severity. Validate frame hashes/pixel parity on
generic scenes, then validate save format and lifecycle behavior. Only
consider a device release after exact-source compilation and on-device
regressions pass. Do not interpret synthetic microbenchmarks as a promise of
FPS improvement.

The dedicated GitHub workflow on the candidate branch runs the standalone
synthetic tests, extracts only the generic vendor archive, validates the
source integration, and syntax-checks the generic renderer and mobile
frontend. It does not build or execute title code or package an APK.
