# Stage 043: single-install independent Android renderer comparison

042 complete (run 52421381894, artifact 18103266133, SHA256
276a9489dea81a0a14af93f0ed4c0aa2b72fd2e376172a0d423ac50d8bde8de2).
On that host, neither variant reproduced the 041 >=8ms shoulder in the
421-frame heavy interiors. 042 candidate p95 5.275, 4.547 ms vs control
6.567, 6.552; average 3D barrier off-CPU 0.0025, 0.0041 ms vs 0.3162,
0.2982 ms. All six runs had no underruns or skipped draws. These are
promising generic host results, not an explanation of 041's variable
tail or evidence about the installed accelerated game. 041 remains HOLD.
No more repeated host performance screens.

043 tests the exact source-qualified 040 pair on the physical device.
Reuse 041's original guest fixture digest ea0f91e06f14482a2bc5a677fb9857d188663f20b35ffcae7fdc27dc211395d8,
common minimal generic two-rectangle adapter and stable 026 mobile audio
policy. Both runtimes compile all renderer-dependent units from pinned
generic source with identical normalized compiler commands and only the
040 renderer/identity differences. One shared SDL2 with actual Android
audio/presentation, FreeBIOS, no title banks or title-specific UI, optional
HLE, retail BIOS, game media or cartridge import. 042 profiling disabled.
Single separate package org.finalfade.nds043lab, not a game update, no
network/storage permissions, no access to another app's saves, no signing
key reuse. Raw signed 16K-aligned ARM64 APK; local/build checks are not a
physical install guarantee. CI delivers only APK/report/pair, not keys.

Instructions: install the extracted raw NDS_Renderer_AB_043.apk (do not
rename the outer GitHub artifact ZIP). Open, unfold, keep landscape, keep
foreground, tap Run all six comparisons. Six runs are 960 frame each,
control/candidate, candidate/control, control/candidate. Fresh private
runner process per run; app collects one report, and stops for interruption,
timeout or thermal status change. No user game, save/load, title audio or
user ROM. The diagnostic is a fixed 48-triangle independent workload with
a quiet original nonmusical tone. Observe visual/audio issues, save report
ZIP through system document picker, upload that report (not the fixture).
Thermal status can miss temperature/frequency differences; no root or
faked thermal data. Allow time for phone to cool between separate series.

Analyzer verifies all six, lifecycle, device display/thermal/driver/rate/
quantum identity and final frame hash, actual 040 measurements and unchanged
041 gates (5% heavy p95 improvement per pair, p99 cadence/core+present
limits, long gap counts, no shortage/extension/skip regressions, FPS).
Includes all frames in matched interior ranges. Incomplete series is
unqualified; do not discard unfavorable runs or tighten/loosen gates after
reading. A passing generic-device screen would be useful renderer evidence
only, not a replacement game binary or guarantee of original title
performance/audio/save behavior. Actual accelerated existing app remains
a different architecture; do not compare absolute FPS against this lab.
