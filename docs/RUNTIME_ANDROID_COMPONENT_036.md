# 036 Android native component

The 026 Android reference in the existing packaging record is ARM64, API 28,
NDK r27b. Its software renderer is embedded in the native runner, not a
separate shared library. The validated 036 source changes are already
consolidated; there is no need to run the old synthetic diagnostics again.

The new workflow compiles just four actual generic native units for ARM64:
the optimized GPU3D software renderer, its generic GPU device caller,
its generic runner bridge, and the unchanged device-state stream
implementation. The script validates the source archive and the exact
036 renderer/header pair, and confirms only the four renderer source/header
paths changed. It extracts an explicit allowlist of generic files and
license notices; title banks, ROMs, APKs, firmware, audio and guest code
are not accessed or packaged.

The package contains a static archive, ARM64 relocatable objects, the
corresponding generic source tree and licenses, a build report, and
SHA-256 checksums. The workflow verifies that each object is AArch64,
that the expected native bridge and renderer symbols are defined, and
that the four objects pass a relocatable link. This is not a standalone
Android shared library or APK. The remaining generic runner dependencies
are intentionally unresolved. The final generic runtime link has not
occurred.

## Reproduction

For a Linux development host with NDK r27b already installed:

```sh
python3 tools/build_nds_renderer_036_android.py \
  --archive sources/vendor.tar.xz \
  --ndk /path/to/ndk/27.1.12297006 \
  --out /fresh/path/nds-renderer-036-android
```

The expected downstream approach is a clean rebuild of the maintained
generic runtime against the matching 036 source/header revision. Do not
replace libmain.so, mix pre-036 renderer or bridge objects with the
new private renderer layout, or treat the static archive as an APK.
The archive is a developer component for ARM64 compilation and
integration, not an installable app or an end-to-end performance claim.

No pacing, audio, save API, game logic or existing installation was
changed. The host parity and bridge tests in the prior commits apply to
the same source hashes. The next meaningful runtime evaluation is still
a real-workload comparison after the generic renderer is integrated into
a developer-maintained Android runtime.
