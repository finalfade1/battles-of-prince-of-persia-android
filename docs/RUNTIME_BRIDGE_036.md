# 036 — production generic bridge compatibility gate

This follows the existing 036 direct renderer parity and comprehensive audit.
It is not a new phone diagnostic and does not build a game or APK. It closes
the next integration gap: compiling the exact changed renderer together with
its actual production C++ video bridge and running the framework's original
generic video-state regression, not just a stand-alone renderer fixture.

## Reproduce

```sh
python3 tools/test_nds_renderer_036_bridge.py --archive sources/vendor.tar.xz
```

The tool requires a C++20 compiler (GCC by default) and Python 3. It hashes the
pinned vendor archive (SHA-256
`fbf7add62fe37bc5041be3a0d8559f7db21a30fac099916b2c7695b98252e2ca`),
extracts only the enumerated generic source/header dependencies and the
upstream video-state fixture, and constructs independent 026 and 036 trees.
The source check must refuse 026; it then applies and verifies 036 and
confirms the complete selected non-renderer source inventory is unchanged.
It compiles each revision from scratch (no lab macros, no object reuse), with
the same software-mode production video bridge, VRAM, 2D, profile, and
vendored renderer/serializer C++ units used by the archive's
`video_savestate_test` target. The upstream test's title-patch declaration
is required by GPU2D; the existing test stub disables the hook, and no
title-patch source or generated guest code is built.

The original upstream regression covers threaded mid-frame 2D/VRAM capture,
worker draining, repeated loads, deterministic 3D device restore, validation
and rejection of corrupt saved streams, and projection state roundtrips.
A new original synthetic fixture submits 96 colored polygons directly to
the generic geometry FIFO. It exports the GPU3D device stream, uses the
actual threaded bridge to import each revision's synthetic checkpoint in
a fresh process, and reads 49,152 color and 49,152 attribute words. All
four directions (026→026, 026→036, 036→026, 036→036) must reproduce every
byte of the input checkpoint and all captured raster bytes. Both
independently rendered rasters must match.

## Independent checkpoint nuance

The underlying framework serializes raw `CmdFIFOEntry` union storage
(including three compiler-padding bytes following its 32-bit parameter
and 8-bit command). The fixture drains its command FIFO and pipe. The
first local comparison found one differing byte at wrapper offset 2133,
a padding byte of an empty command-pipe entry. Same-version fresh
processes were internally consistent; cross-version imports reproduced
their entire source payload byte-for-byte. Rather than claim independent
raw device dumps are necessarily identical, the gate allows differences
only in the documented padding of emptied FIFO/pipe entries, reports every
such offset, and requires exact bytes elsewhere, including the timestamp.
**It does not mask those bytes in any actual re-export comparison or alter
the serializer.** No saved user state is included or tested.

The CLI emits a report with source, header, archive and host executable
hashes. The workflow checks the report automatically on 036 changes and
uploads only text. No application or executable is published.

## Evaluation status

This validates a genuine production-bridge integration on the host, with
a test entry point/stubs, not a fully linked Android application. It does
not establish guest CPU timings, installed APK behavior, platform audio,
full game state, or Android performance. 036 remains a renderer-only
opt-in generic source change. The baseline normal build does not
automatically enable 036. A developer maintaining the generic runner
must explicitly apply 036 then run the strict `--check` before compilation,
and build in a clean separate directory; the check does not inspect the
result of an unrelated previously compiled binary.

The next decision requires one real-workload A/B on the maintained runtime,
with the same checkpoint and existing classic audio and save settings;
no additional diagnostic phone app is necessary. Keep a backup and do not
uninstall the working application. Do not promote further pacing,
texture-cache, audio changes, or worker tuning until this single-variable
comparison has been made.
