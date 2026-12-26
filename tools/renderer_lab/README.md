# Generic NDS runtime recovery lab 032

Read [the diagnostic notes](../../docs/RUNTIME_RECOVERY_DIAGNOSTIC_032.md)
for the candidate selection, measurement boundaries, production trace and
interpretation.

This isolated benchmark compares the actual generic melonDS software
renderer with the 027 scanline schedule to the cumulative 030 path.
For each of two threaded consumption modes (jump and stream), default
two repetitions cover 30 light, 90 heavy and 90 recovery frames.
Full final color, attribute and depth buffers are compared on both
layers for every pair; a separate concurrent scanline-fence stress test
checks 96 generations and 3,072 requests. Host wall and worker CPU time
are reported separately. The virtual audio-buffer replay uses the
unchanged 027 policy with synthetic callback timing and fixed extra CPU
and presentation costs; it is not audio output or real gameplay.

Build from a pristine generic runner only:

```sh
bash tools/renderer_lab/build.sh /path/to/vendor/ndsrecomp/runner /tmp/lab host
/tmp/lab/renderer-lab 2
```

Optional SANITIZE=1 enables host ASan/UBSan. Android ARM64:

```sh
export ANDROID_HOME=/path/to/android/sdk
export ANDROID_NDK_HOME=$ANDROID_HOME/ndk/27.1.12297006
bash tools/renderer_lab/android/build-apk.sh /path/to/vendor/ndsrecomp/runner /tmp/lab-apk
```

App ID org.finalfade.ndsrecovery032, SDK 28+, ARM64, independent test key.
No title data, firmware, game files or game saves are read or modified.
Run while the phone is cool, keep the app open, and return the entire
report. Real gameplay collection requires a separate developer integration
of the optional recovery trace.
