# Generic NDS renderer A/B lab

This is a standalone regression/benchmark app, not a title port. No ROM, BIOS,
save, authored game scene, title source, game asset or guest code is needed.
The actual archived generic software rasterizer is built twice: control 027 (with the scanline index applied) and
candidate 028 (exact prepared-Z interpolation and direct depth dispatch,
lazy perspective and unneeded texture-coordinate gating). The baseline class and
four exported depth helpers are renamed to permit linked A/B tests. Both receive
identically seeded synthetic geometry. The bridge supplies flat texture data
and semaphore/thread primitives; it does **not** test VRAM-coherence mapping,
guest CPU, audio, the 2D compositor, Android surface presentation or title FPS.
The working tree of the archived runtime is not changed.

Cases: light triangles, dense overlap, many small animated polygons, near-limit
very sparse geometry, procedural direct-color texture effects, 448-pixel
wide geometry, empty frames, and heavy-to-empty transitions. Polygon types
include triangles, quads, horizontal, degenerate, translucent, wireframe, shadow
and depth variations. Extra cases include fully occluded Z layers, fully visible layers, dense
textured blends and equal Z/W depth. Both inline and threaded paths run. All
color, attribute and depth words in both raster layers are compared, including cached repeats
and the immediately following empty frame. Failure returns a coordinate and
values; all non-empty cases must have actual polygon-covered pixels.
250,000 independent integer Z interpolation checks are also run.
Two warmup passes then 30 measured frames per scene/mode; measured A/B order
alternates. Median, p95 and peak are printed in milliseconds. Recovery timing
groups the first empty frame after each heavy fixture. This is not a full
emulator performance or device thermal qualification.

Build/reproduce (unpack only the framework archive; use a pristine runner):
```sh
bash tools/renderer_lab/build.sh /path/to/vendor/ndsrecomp/runner /tmp/lab host
/tmp/lab/renderer-lab 30
```

Optional: set SANITIZE=1 for the host bridge and renderer. Android ARM64 build:
```sh
export ANDROID_HOME=/path/to/android/sdk
export ANDROID_NDK_HOME=$ANDROID_HOME/ndk/27.1.12297006
bash tools/renderer_lab/android/build-apk.sh /path/to/vendor/ndsrecomp/runner /tmp/lab-apk
```

Requires SDK 35, build-tools 35.0.0, JDK, NDK, zip. App ID
`org.finalfade.ndslab028`, min SDK 28, ARM64 only, disposable testing key, no
Android permissions. It does not replace or read the existing game app. It
reports device model, ABI, thermal status, and native timings and parity;
reports remain on-device unless shared by the user.

Device protocol: close other apps, let the device cool, use the normal unfolded
playing position, run once, copy/share the complete report. Run a second time
after a short cooling interval; compare p95 against median and check thermal
status. Both runs should PASS and have the same digest. The 16.7 ms nominal
60 Hz **whole-frame** budget cannot be compared directly with renderer-only
times to certify FPS. Treat sparse-scene gains and dense-scene plateaus as
separate findings. Do not claim that a synthetic test alone resolves the
reported attack or recovery slowdown.
