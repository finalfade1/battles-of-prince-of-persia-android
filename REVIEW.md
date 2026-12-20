# Battles of Prince of Persia for Android

## Status on December 19, 2026

**0.1.1-audio is the working baseline.** The user confirmed smooth audio
on the Razr Fold after severe stuttering on 0.1.0. Preserve these audio settings.
The October 10 checkpoint records one campaign session. Prioritize save
recovery, fold transitions and continued campaign testing next.

| Area | Evidence | Limit |
| --- | --- | --- |
| Execution | 73 ARM7/ARM9 banks compiled from the EU AB2P game, with a fallback interpreter. All 73 dispatch hashes match the manifest. | The last recorded campaign continuation still used the ARM9 interpreter for 19,314 instructions across 786 entries. This sample does not measure the entire game. |
| Progress | Earlier host session reached language selection, campaign, mission selection, tutorial and first board. The map scrolled during D-pad and stylus input. A core state was saved. | No complete campaign or multiplayer session. That state write does not establish that battery saves survive a phone restart. |
| Controls | Recompiled and passed 87 layout/input checks, SDL multitouch integration and the cached control rendering tests. | Verify physical folding, cover-screen transitions and resume while holding controls. |
| Sound | Recompiled and passed synthetic scheduling stall, large callback, refill and bounded drawing checks. | The user confirmed smooth playback on the Razr Fold. Latency and long sessions remain unmeasured. |
| Artifact | Both archived copies of the APK match the SHA-256 in provenance.json. The native library matches too. Checked ZIP integrity, main library load alignment, JNI exports and certificate fingerprint. | The original packaging report records APK v3 signature verification. No fresh Android build or device run was performed in this review. |

## Findings in priority order

1. **Protect installed data.** The old script could silently create a different
   key. The repository requires the original private signer and checks its
   fingerprint. The old checkpoint exporter could include the key and saves.
   The replacement exports committed files only. Keep the original backup private.
2. **Preserve quick saves.** The runner checks the exact build ID. Building the
   unpacked framework beneath a Git checkout could replace `3a57236-dirty` with
   the outer commit. The build limits Git discovery and checks the generated
   header. Confirm an existing quick save loads before relying on a rebuilt APK.
3. **Preserve the working audio settings.** The original reserve was about 63 ms.
   The new target starts around 250 ms for typical small callbacks. Repeated
   underruns can raise it to about a second and it does not decay during the
   session. Listen for delayed effects as well as gaps. The player may skip up
   to two consecutive display draws to protect sound while continuing simulation.
4. **Correct the version label in the next APK.** SetupActivity hardcodes
   0.1.0 while the manifest says 0.1.1-audio (code 2). Read the installed
   version from the package manager. The launcher source is preserved here.
5. **Check save recovery.** The menu can export the 8 KiB game save but has
   no corresponding import action. Quick saves are separate. Do not uninstall
   the app to troubleshoot an update.

## Next device check

On the working build, export a game save, check an ordinary save after
a restart and test quick-load separately. Fold and reopen during a mission,
then check the controls, stylus alignment and audio after resume.
If audio breaks up, use **MENU → Export runtime log** before relaunching.
The log is replaced on launch. Compare five-second `[mobile-audio]` lines
around the incident. Rising `empty_pulls` with a low `queued_ms` indicates
buffer starvation. Compare `emu_ms` with `present_ms` to identify long CPU
or drawing work. If the queue stays full, investigate output scheduling and
the Android audio path before increasing the reserve again.
