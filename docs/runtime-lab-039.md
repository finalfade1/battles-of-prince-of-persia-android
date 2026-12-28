# Runtime Lab 039 — local cartridge diagnostic
Builds an independent ARM64 Android app using the byte-identical 037 native runtime and SDL2, verified by 037/038 device reports. 038 delivered 1,980 frames with no underruns in its original workload sweep. This step replaces the fixture with an Android document picker for a user-authorized raw NDS image; no cartridge or firmware dump is supplied. Generic FreeBIOS direct boot compatibility is unverified for arbitrary images. No title-specific recompilation, assets or frontend are added.

- Separate package org.finalfade.nds039lab, no network permission or access to installed app data.
- Copy and verify input locally (header bounds, SHA-1 / SHA-256). Optional matching raw 8192-byte EEPROM save is private and copied per session; with no save import, persistence is disabled. Source files never change.
- Dual stacked SDL screen surface with physical-controller support from the existing runtime and on-screen controls outside the surface. Mark lag while playing to annotate timeline; Finish test requests normal SDL quit. Ten-minute guard.
- Report allowlist: summary, timeline, device, process exit, runtime log, performance JSONL. No ROM, saves, or savestates in report.
- Build gates: Java import unit checks on artificial non-game bytes, exact runtime hashes, native bridge compilation, Android package compile, signature check, 16 KiB alignment, archive integrity, no bundled cartridge or game audio.
- Device gate: actual cartridge boot, controls, and gameplay performance on the target Razr Fold are not verified by CI. If a cartridge cannot boot, export the startup report; do not infer gameplay performance.
