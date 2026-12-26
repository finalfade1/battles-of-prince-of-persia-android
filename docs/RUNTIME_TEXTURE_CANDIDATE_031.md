# Generic NDS texture candidate 031

## Physical-device evidence: 030

030 matches 3,552 paired frames / 1,111,228,416 buffer words / 10,348 live
rows and deterministic digest 75e98a854f8ac4be; thermal status 0 -> 0.
029/030 inline visible Z median 18.362 -> 10.209 ms, opaque linear
12.493 -> 6.126 ms; threaded jump visible 26.202 -> 14.632 ms, opaque
linear 17.954 -> 8.985 ms; threaded stream visible 47.713 -> 22.443 ms,
opaque linear 35.680 -> 16.867 ms. CPU times corroborate. Stream dense
overlap p95 32.392 -> 47.630 ms regresses; stream dense textured blend
38.307 -> 24.048 ms improves but median 17.516 -> 18.499 ms regresses.
Empty recovery is already very small (0.217 -> 0.228 ms p95 after heavy
stream scenes). This is synthetic evidence only, not a battle benchmark.
Retain candidates 029/030 as experimental pending repeated real use.

## 031 exact texture reuse

The software renderer's original TextureLookup arithmetic shifts s16
fixed-point s,t by four bits before all address and wrap rules. Packing
their unsigned high twelve bits forms a bijective 24-bit key for the
integer coordinates including negatives. A 0xFFFFFFFF sentinel is never
a valid key. Reuse the last decoded RGB and alpha on equality only, retain
the original TextureLookup and channel expansion on misses. RenderPixel's
toon/highlight/decal/modulation/alpha rules and depth/edge writes unchanged.
No shader-output caching (vertex colors vary). State is local to one
polygon scanline, never shared or persisted. The runner updates its flat
texture/palette snapshots before starting render work; the original sampler
already relies on immutable snapshots during the frame.
No guest assets, title logic, firmware, timing, audio or save changes.

## Tests

15 original synthetic scenes, including new visible magnified textures
and mixed formats, all 7 formats with varied wrapping/flip, alpha and
palette/texture data changed per fresh frame. Separate direct shader
sequence tests exercise 7 formats, all 16 wrap flag combinations,
4 blend modes, highlight on/off, zero-index transparency on/off, alpha
0/12/31, 2 generations of random texture/palette data, repeated signed
integer coordinates with changed fractional bits, extremes -2048/2047,
multiple sizes, base address wrap. 10,752 sequences, 1,032,192 samples,
digest 96fa217bb8202f57. Full renderer local: 4,128 paired frames,
213,516,288 positions, 1,281,097,728 words compared, 11,940 live rows,
digest 7618679b10a7150b, no mismatches. Fence stress passes. Source
application and reapplication idempotence, incompatible pristine source
rejection without edits, and syntax check pass.

Initial host timing (030/031):
- inline visible magnified texture median 26.366 -> 19.007 ms
- threaded-stream magnified median 32.176 -> 24.766 ms, p95 40.824 -> 34.289 ms
- inline dense textured blend median 6.270 -> 5.992 ms
- stream dense textured blend median 10.029 -> 8.737 ms
- inline textured effects median 2.432 -> 2.540 ms (regression)
- stream mixed texture formats median 2.025 -> 2.260 ms (regression)
- inline magnified p95 42.733 -> 51.610 ms (regression)
Host scheduling noise and compilation load affect this run; compare
independent CI and physical device before selecting. Cache reuse can be
ineffective when every sampled texel differs and adds overhead.

Optional after candidate 030:
```sh
python3 tools/apply_nds_texture_perf.py --runner-root /path/to/runner
```
Separate Android diagnostic app org.finalfade.ndslab031; no title data,
guest execution or save data; not a production release.

Final validation: explicit sequencing of test RNG calls (test-only)
ensures input ordering across compilers. Two 30-repeat host runs and
independent archived-source CI run 52013989559 match both hashes:
renderer 7618679b10a7150b; shader 96fa217bb8202f57. ASan/UBSan passed
645 paired frames / 200,171,520 words and the shader sequences; leak
detection disabled because of the host ptrace limitation.
CI median inline magnified 22.786 -> 18.451 ms, threaded-stream
23.667 -> 19.379 ms; dense textured blend stream 7.460 -> 7.192 ms.
Inline textured effects 2.834 -> 3.024 ms and mixed stream
1.405 -> 1.542 ms (regressions). Stream post-heavy empty p95
0.169 -> 0.197 ms; CPU p95 0.144 -> 0.148 ms.
Signed Android ARM64 diagnostic verified at build; artifact ZIP/APK
SHA-256, AArch64 JNI and 16 KiB ELF LOAD alignment verified.
Device validation pending. No production release.
