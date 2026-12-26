# Generic NDS renderer 028 / 029 synchronization A/B lab

The test uses the actual generic rasterizer, original synthetic scenes, and a
test-only platform bridge with the same mutex/CV semaphore structure as the
generic runner. It does not contain or execute game code, firmware, ROMs,
title data, guest CPU logic, audio, 2D compositing or Android display rendering.

The control includes the 027 and 028 generic changes. Candidate 029 replaces
unconditional per-scanline semaphore posts and accumulated tokens with a
demand-driven, line-specific readiness fence. Exact finalization order and
frame-completion semaphore remain unchanged. It is opt-in, not a release.

Test modes: inline (negative control), threaded-jump (request row 80 before
whole-frame completion, like the previous lab), threaded-stream (request
every row immediately). Same original expanded 11 scenes; 2 warmups and 30
measured pairs per scene/mode, alternating A/B. Full color, attribute and
depth parity on both layers; extra copies taken while requested lines become
available, checked against final rows for fresh and cached frames. A
standalone concurrent fence test checks 96 generations with 3,072 requests,
including skipped, repeated, out-of-order and simultaneous requests and zero
unnecessary idle notifications.

Report elapsed wall and renderer CPU-thread time (two clock reads per frame,
test-only). In inline mode CPU time is caller CPU; threaded modes report
only worker CPU, not consumer waiting/copy CPU. Notification calls count all
timed, warmup, and live-row frames; these are not kernel context switches.
The stream scenario is a rendezvous stress rather than a full runtime
consumer doing useful 2D work. Exact run-to-run timing comparisons require a
stable device; thread scheduling and CPU migration can still dominate tails.

Build from a pristine generic runner only:
```sh
bash tools/renderer_lab/build.sh /path/to/vendor/ndsrecomp/runner /tmp/lab host
/tmp/lab/renderer-lab 30
```

Optional SANITIZE=1 for host ASan/UBSan. Android ARM64:
```sh
export ANDROID_HOME=/path/to/android/sdk
export ANDROID_NDK_HOME=$ANDROID_HOME/ndk/27.1.12297006
bash tools/renderer_lab/android/build-apk.sh /path/to/vendor/ndsrecomp/runner /tmp/lab-apk
```

App ID org.finalfade.ndslab029, SDK 28+, ARM64 and independent test key.
No Android permissions. It does not modify game apps or saves. Run two
cooled repetitions and share the entire report, including worker CPU time,
notification counts, and p95 and peak wall time.
