# Generic NDS raster candidate 028

Candidate 027 hardware A/B (one ARM64 Android diagnostic run): 1,216 frame
pairs matched color/attributes, digest d63ee1b9faf54127, thermal status 0 -> 0.
Inline median milliseconds (026-027): sparse 2.459 -> 1.202, animated 6.671 ->
5.910, texture 3.399 -> 3.023, dense 20.197 -> 20.310. Threaded dense p95
34.898 -> 40.297 ms, post-heavy empty p95 0.385 -> 0.278 ms. These observations
are synthetic raster times, not title FPS and not end-to-end recovery.

028 is independent, opt-in, and preserves the 027 code and release.
The new patch uses exact integer prepared Z coefficients (same quantization,
no approximate reciprocal), skips perspective computation for Z-buffer pixels
that never pass depth, omits unused texture-coordinate interpolation and
selects the unchanged depth test with a compile-time call at scanline dispatch.
All alpha, fog, shadow, edge, depth comparison, raster order, interpolation
precision and W-buffer semantics remain on the original path. Extra template
specializations increase native code size; inspect on-device performance and
tail latency rather than assume universal gains. No new frame skipping,
overclock, guest changes, title assets, game data or save changes.

Apply to an unpacked generic runner only, after applying the 027 patch:
```sh
python3 tools/apply_nds_runtime_perf.py --runner-root /path/to/runner --native-root native
python3 tools/apply_nds_raster_perf.py --runner-root /path/to/runner
```
Both source files are verified before any 028 write. Reject incompatible
anchors. Reapply is idempotent. Build the isolated lab according to
tools/renderer_lab/README.md. Baseline for this lab is **027**, not 026.

Expanded host validation: 1,984 frame pairs, 104,595,456 pixel positions,
627,572,736 color/attribute/depth words across both layers; 250,000 independent
prepared Z cases (including both directions, equal depth, wide/zero-width
spans), zero mismatch, digest 4c77cff320c0d57b. Shadow, textured, untextured,
equal Z and W, occluded/visible layers, cached frames and heavy-to-empty paths
covered. Inline dense median 21.472 -> 11.235 ms, occluded 13.370 -> 6.272 ms,
dense textured 14.362 -> 8.297 ms on local host reference; timing noise and
regressions in individual tails remain. See CI results for exact archive
validation; this is not a full guest runtime test. No title APK built.

Android diagnostic stands alone and uses package org.finalfade.ndslab028.
Run two cooled repetitions, note thermal status, compare 027/028 medians,
p95 and peak for dense, visible and occluded layers. Validate exact parity.
Device test required before drawing conclusions about Android performance.

## Exact archived source / Android build verification

GitHub Actions run 51989889510 passed all steps: full expanded parity,
production patch anchors/idempotence and syntax, ARM64 NDK link, Java UI,
APK v3 signature, ZIP alignment and artifact upload. Same 1,984-frame
digest 4c77cff320c0d57b and 250,000 Z cases as the local host. CI inline
median dense 20.147 -> 9.702 ms, occluded 13.701 -> 5.283 ms, dense
textured blend 13.312 -> 7.299 ms. Threaded dense p95 21.833 -> 10.891 ms.
Visible layers remain expensive and equal W/Z medians are approximately
unchanged. ASan/UBSan local expanded test (3 measured passes) passed
310 frames and 250,000 Z cases with LeakSanitizer disabled for this sandbox.

Artifact: https://github.com/finalfade1/battles-of-prince-of-persia-android/actions/runs/51989889510
APK SHA256: 55e8d25a6265683102833260ab11614d11e2e7e716e1a10c16ff02680f59fc9f
Native ELF is ARM64 and has 16 KiB LOAD alignment. Artifact and APK SHA256
were verified on download. 028 Android execution remains pending.
