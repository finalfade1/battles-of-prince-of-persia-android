# 041: matched generic host runtime screen

040 qualified the exact renderer pair and source/ARM64 objects; it did not fully
link, run, or measure a paired mobile-policy frontend. 041 fills that specific
gap without sending another phone APK. Keep the installed working build untouched.
The 039 generic interpreter was not a fair A/B against the accelerated installed
runtime, so we do not reuse its performance as a control.

The generic host-only build reconstructs the reproducible 040 pair from the
hash-locked generic source archive and the stable 013/023/026 mobile-policy headers
and frontend patches. The common original adapter renders two rectangles with the
same SDL2 software renderer, dummy video and dummy audio device. There are no
title banks, retail BIOS, title-specific patches or launcher, game assets,
external cartridges, or optional title HLE modules. FreeBIOS and an original
independent ARM9/ARM7 diagnostic program are used. The original fixed 48-triangle
fixture varies coverage in three phases (light, heavy, recovery); guest CPU loop,
geometry count and diagnostic tone remain fixed. The fixture is not an existing
game or a proxy for its actual workload. The workflow outputs only reports/logs.

## Predeclared screen

- Reject source or compiler command differences other than the exact 040
  renderer files/headers and measurement identity. Use a single shared SDL2.
- Compare the guest status, elapsed cycles, both RGB framebuffer hashes and
  sampled deterministic PCM at five matched checkpoints. Reject a mismatch.
- Run each variant with the common observer off, then three alternating paired
  order trials with it on; 960 completed frontend frames each. Require same final
  image hashes, intact per-frame/counter accounting, same audio callback quantum
  and no synthetic presents or governor changes. Full run and phase metrics
  include all captures; no timing outliers silently eliminated.
- Phase ranges are matched frame indices with startup/transition margin.
  5% or greater lower heavy-phase core p95 in each pair; heavy core+present
  p99 no worse by >0.5 ms, cadence p99 no worse by >1 ms, no additional >50/100 ms
  gaps, no additional audio underruns, extensions or skipped draws, and full-run
  completed FPS no worse by >0.5. Report light and recovery as well. A failing
  screen is HOLD, not permission to change unrelated knobs.
- Only a host screening result. Host timing/SDL dummy callbacks are not physical
  ARM64 Android timings or audible playback. Generic CPU dispatch, presentation,
  scheduler and workload differ from the accelerated existing app. This cannot
  establish device speed, subjective sound quality, saves, or actual game parity.
  No promotion or production APK. Real-device comparison must preserve execution
  architecture and settings; do not replace the working install with a generic
  interpreted emulator or inject a native library into it.

