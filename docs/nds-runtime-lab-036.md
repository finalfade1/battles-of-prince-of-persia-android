# Independent Android Runtime Lab 036

The device validation app is independent of all title-specific apps. It embeds
the exact two verified ARM64 shared libraries from Actions run 52221366439 and
checks their SHA-256 before packaging and again from the signed APK. It builds
only a small JNI event/log bridge and original, synthetic dual-core NDS
homebrew fixture (solid geometry, changing frame counter, low-volume fixed
test tone). The host gate checks guest progress, nonuniform changing pixels,
nonzero alternating PCM, and a save/load guest-counter round trip on the same
generic source. This is not an Android device performance measurement. The successful host gate is recorded in run 52304847278. Packaging-only retries reuse that result only if the fixture and all gate input hashes match; changed inputs require a new host gate.

Package: org.finalfade.nds036lab. Android API 28+, ARM64. No storage or network
permissions; no game assets, original title code, copyrighted firmware,
or access to another app's data. FreeBIOS direct boot. An ephemeral test
signing key is used; another build may require uninstalling this test app only.

Open NDS Runtime Lab 036, keep the device unfolded and app in foreground,
lower the volume, and choose Start automatic test. It waits for real
performance records, requests two save/load pairs, measures recovery, and
returns to the launcher. The app can share or save a ZIP with native log,
timing JSONL, action timeline, device metadata and optional observations.
A successful queued SDL event is not recorded as a successful savestate:
the report uses the runtime's own save/load result records.

The workload is synthetic and the frontend generic. It cannot demonstrate
title-specific frame-rate improvement or save compatibility with a different
app. An APK build is not a physical Android launch test.
