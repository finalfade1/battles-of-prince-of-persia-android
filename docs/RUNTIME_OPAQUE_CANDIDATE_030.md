# Generic NDS opaque interior candidate 030

## Input evidence

Candidate 029 physical ARM64 device report: 2,976 frame pairs, 941,359,104
buffer words, 8,756 live rows, digest 151fc6d4cf9ebe7e (matches deterministic
host and CI). Standalone fence test passes. Thermal status 0 -> 1.
028/029 threaded-jump notifications 125,547 -> 1,029 (-99.2%);
stream 125,547 -> 46,096 (-63.3%). Jump dense p95 30.922 -> 26.115 ms,
small polygons 12.308 -> 8.914 ms, dense textured blend 25.881 -> 18.123 ms.
Stream post-heavy recovery p95 0.423 -> 0.304 ms, worker CPU p95 0.294 ->
0.184 ms. Stream dense textured blend p95 regresses 17.322 -> 25.349 ms;
visible layers still 42.879 ms p95. The thermal change, code layout and
scheduler variance limit causal attribution, especially for inline tests.
Keep 029 experimental until retested. No game timing / full-runtime speed
claim follows from synthetic results.

## Exact optimization under test

030 specializes only ordinary polygon interior spans where yedge==0, Z
buffering, no texture sampling, no shadow, no toon/highlight, alpha==31,
and alpha reference <31. The same prepared Z interpolation and depth-test
function are used; original hidden layer fallback remains. RGB interpolation
and original u8 casts are retained, all three buffer writes identical.
No alpha blend or edge coverage computation is possible for these pixels.
Other pixels, incl. boundaries, texture formats, W depth, wireframe, shadow,
toon/highlight, alpha rejection, retain the original path. No resolution,
guest state, frame pacing or audio changes. The 029 fence is identical
in control and candidate. No new production timing counters.

## Validation

The lab tests both renderer paths using synthetic scenes; original 11
scenes plus opaque equal-W linear layers and mixed blend/alpha gates
(disabled texture sampling with nonzero texture params, toon/highlight,
alpha ref 0/30/31, AA and shadow rules). Reused and live rows checked;
alpha-ref 31 must suppress all polygon writes visible in top attrs.
Initial host prototype passed. Expanded final local run: 3,552 paired frames,
185,204,736 positions, 1,111,228,416 compared color/attribute/depth words
across both layers, 10,348 live scans, digest 75e98a854f8ac4be. Fence stress
passes 96 generations and 3,072 requests. Exact production edits are
idempotent; pristine input rejected without writing; syntax check passes.

Local final timings, 029/030 median:
- dense overlap inline 8.690/6.900 ms
- visible layers inline 13.718/11.546 ms
- opaque linear inline 11.336/8.411 ms
- visible layers threaded-stream 17.509/13.692 ms
- opaque linear threaded-stream 13.639/10.192 ms
- mixed gates inline p95 16.068/17.440 ms (regression)
- dense textured blend stream p95 11.804/13.003 ms (regression)
No guarantee of same results on ARM64; timing under scheduling load is noisy.

Optional patch after the earlier generic changes:
```sh
python3 tools/apply_nds_opaque_perf.py --runner-root /path/to/runner
```
Lab app ID org.finalfade.ndslab030 (separate from game and older labs),
SDK 28+, standalone ARM64 diagnostic only. No title data, assets, game
execution, or save data. No production release or automatic selection.

Final validation: ASan/UBSan 3 repeats (555 paired frames, 173,629,440
buffer words, 10,348 live rows) passed with leak detection disabled because
the host ptrace environment blocks LeakSanitizer, not a confirmed leak check.
Independent archived-source CI run 52013161075 passed full 30 repeats
with the identical final host digest 75e98a854f8ac4be. CI inline dense median
7.443 -> 6.053 ms, visible 11.642 -> 9.512 ms; stream visible p95 12.107 ->
10.033 ms. Stream post-heavy recovery p95 0.216 -> 0.299 ms regressed
while CPU p95 remained essentially unchanged (0.162 -> 0.159 ms).
Signed isolated APK passed signature and zipalign checks, archive and
APK SHA checks, and expected ARM64/JNI/16KiB ELF checks. Device test pending.
