# 046 — 2D completion wake experiment

The phone trace showed 298,451 scheduler-to-worker wakes across two threads. Their function identities were not sampled. This motivated investigation of worker coordination. The installed app recorded 14 of 20 short audio pulls in two slow intervals. No audio changes are bundled.

I discarded a paired publication signal experiment after slower wall times under load. The remaining opt-in change keeps immediate publication for every row. A worker checks for an actual waiting scheduler before locking the shared mutex on completion. Only the final completion for a pending drain needs to notify. The scheduler registers its target and rechecks completion while holding the mutex. Sequentially consistent target publication and completion prevent both sides missing the transition. A bounded wait remains. Capture ordering, queue depth, worker count, Classic Audio, saves, and rendering algorithms are unchanged.

Default builds retain the original 2D path. NDS_WAKE046=1 selects the experimental change during source preparation. NDS_WAKE046=0 restores the exact original source. The helper verifies both source digests. No release update or signing change is included.

## Host checks

Run bash tools/nds046/check.sh on Linux with GNU g++ and GNU ld. The check unpacks the generic renderer in temporary storage. Stubbed VRAM and 3D inputs exercise the real CPU renderer and worker pool, two screens, 30 frames, 576 capture writes, immediate and irregular drains, and zero, one and two workers. Expected combined framebuffer and capture digest b40f2e981e298383. Timing is informational. The notify_one count excludes notify_all.

In the unspaced two-worker run, 30 frames took 19.271 ms on the control and 16.757 ms on the candidate. In three alternating comparisons with a 65 microsecond synthetic busy interval per row, elapsed times in ms were 461.972/513.307, 454.363/463.763 and 476.410/528.891 (control/candidate). That workload regressed. Do not promote this experiment. No phone performance gain or real-game compatibility has been established. No extra benchmark is requested from the phone owner.

## Separate profile option

NDS_PROFILE046=1 selects a separate release manifest during launcher packaging. It adds the shell profiling opt-in only. Leave the experimental 2D change disabled for this capture. The original manifest stays untouched. A profile build still requires the original signing environment and matching native binaries. Verify both libraries with the existing 044 byte checker before use. If the signing certificate differs, stop. Never uninstall the working app to replace it. No credentials belong in this branch.
