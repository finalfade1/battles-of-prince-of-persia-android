# Generic NDS pacing diagnostic 033

See [diagnostic notes](../../docs/RUNTIME_PACING_DIAGNOSTIC_033.md).
Runs actual generic software-renderer parity (027 vs cumulative 030)
and replays the identical measured 030 timing sequence against four
experimental synthetic pacing/display policies. No game files, firmware,
ROM, title assets or audio playback. No changes to existing applications.
The matrix covers 128 fixed scenarios per policy with sample conservation
and skip, capacity and forced-stall recovery checks.

Build from a pristine generic runner:
```sh
bash tools/renderer_lab/build.sh /path/to/vendor/ndsrecomp/runner /tmp/lab host
/tmp/lab/renderer-lab 2
```
ARM64 Android, SDK 28+, standalone application ID org.finalfade.ndspacing033.
```sh
export ANDROID_HOME=/path/to/android/sdk
export ANDROID_NDK_HOME=$ANDROID_HOME/ndk/27.1.12297006
bash tools/renderer_lab/android/build-apk.sh /path/to/vendor/ndsrecomp/runner /tmp/lab-apk
```
Run in a cool device, keep the app open, copy the entire report.
