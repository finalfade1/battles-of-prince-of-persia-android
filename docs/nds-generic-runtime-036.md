# 036 generic Android runtime integration

This optional, developer-only build links the already validated 036 generic
software renderer (cumulative 027–030, excluding 031 and pacing experiments)
into the complete generic NDS shared-library target. It stages only generic
framework code, SDL2, and FreeBIOS, disables generated title banks and
title-specific presentation hooks, and does not package any title launcher,
game data, retail BIOS, or APK. It does not change existing app targets or
release branches. The original archive stays untouched.

The workflow performs a clean native ARM64-v8a (API 28) build with NDK r27b.
It verifies renderer source identities before and after building, the empty
title-bank registry, native entry points, renderer/bridge symbols, SDL2 link
dependency, ELF architecture and 16 KiB segment alignment. The resulting
artifact includes the shared libraries, corresponding source dependencies,
license notices, build report, and checksums.

The generic runtime has an independent `generic036` build identity and
different CPU dispatch/frontend from a title-specific app. It is not an
installable APK or drop-in replacement for another app's `libmain.so`.
It does not establish physical-device behavior, audio playback quality,
existing save compatibility, or end-to-end performance. Prior renderer
parity and bridge-state checks remain separate evidence. No audio, pacing
or save-system changes are intended.
