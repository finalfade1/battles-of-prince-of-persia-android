# Generic NDS synchronization candidate 029

One real ARM64 Android 028 A/B run: all 1,984 frame pairs and 627,572,736
buffer words match, digest 4c77cff320c0d57b; 250,000 Z cases pass; thermal
status 0 -> 0. 027/028 inline dense median 20.207 -> 11.450 ms, occluded
13.713 -> 6.944 ms, dense texture 12.913 -> 7.744 ms. Threaded dense
p95 29.790 -> 28.872 ms and threaded texture p95 5.344 -> 12.059 ms.
Threaded visible layers remain slow. These are synthetic renderer results,
not game or full-runtime timing. Threaded work may overlap guest CPU/2D
work in a real runner; do not disable threading based on this lab alone.

The generic runner's actual platform bridge and test bridge use mutex/CV
semaphores. Original row synchronization emits a semaphore post for each
of 192 finalized lines, even when no consumer is waiting. 029 keeps the
same release-after-final-pass rule and replaces accumulated tokens with an
atomic ready-count and demand-based requested-line wake. No rendering
decisions, guest time, audio, frame-completion signal, save format, or
guest content change. Reset must occur at quiescent frame boundaries (same
existing renderer lifecycle contract). No forced changes to CPU affinity,
priority, thread count, or polling/spinning.

The first prototype exhibited a multiwaiter missed-wake race in stress
tests and was discarded. The corrected design ensures only the publisher
retires other consumers' satisfied requests; wait registration and
publication use sequentially consistent ordering with a mutex-protected
condition-variable predicate. Six independent stress repetitions and a
ThreadSanitizer standalone fence run passed, with no reported race.
Test-mode counters/CPU clocks are not part of the production patch.

Expanded local actual-renderer results (028/029): 2,976 frame pairs,
156,893,184 positions, 941,359,104 buffer words (both layers),
8,756 live-row snapshots, digest 543c62d516c347c8; no discrepancies.
Standalone 96-generation test: 3,072 waits, including skipped,
out-of-order and concurrent requests. No-consumer wake count 0.
Threaded jump total notifications 125,547 -> 1,028, stream
125,547 -> 50,860. Jump dense median 10.795 -> 9.868 ms; stream
dense median 11.371 -> 11.734 ms (slight regression), p95
20.472 -> 14.926 ms; some other stream tails regressed. These are
host results; reducing synchronization calls is not a guaranteed wall-time
or frame-rate gain, especially with a consumer requesting every row.

For an unpacked generic runner, apply the prior 027 and 028 edits,
then the explicit optional 029 patch:
```sh
python3 tools/apply_nds_runtime_perf.py --runner-root /path/to/runner --native-root native
python3 tools/apply_nds_raster_perf.py --runner-root /path/to/runner
python3 tools/apply_nds_sync_perf.py --runner-root /path/to/runner --native-root native
```
The new patch checks all source anchors before writing and rejects a
conflicting existing header. Reapply is idempotent; incompatible anchor
rollback test passes. No automatic selection, title packaging, or release.
Android lab uses app ID org.finalfade.ndslab029; device runs pending.

Final lab validation correction: the synthetic shadow fixtures read initial
stencil scratch when coverage is not paired. Initialize both lab-only
stencil buffers to zero after Reset, without changing production code.
The earlier host A/B tests passed but their aggregate digests differed between
machines. The corrected harness produced identical digest 151fc6d4cf9ebe7e
on two local runs and the archived-source CI run (2,976 frame pairs,
941,359,104 buffer words, 8,756 live rows). CI notifications were
125,547 -> 1,034 jump and 125,547 -> 53,878 stream. CI stream post-heavy
empty p95 0.264 -> 0.187 ms; stream dense p95 7.993 -> 8.082 ms. This is
not a general wall-time speedup; benchmark on ARM64 before selection.
CI build 51992457829 succeeded; APK signed, zipaligned, SHA-256 verified,
AArch64 ELF with 16 KiB LOAD alignment and expected JNI symbol verified.
