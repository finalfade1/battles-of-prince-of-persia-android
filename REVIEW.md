# Battles of Prince of Persia for Android

## Android 0.2.0

Touch mode is the new default. See the [control audit](CONTROLS.md),
[host checks](validation/v0.2.0/host-tests.txt) and
[signed package record](validation/v0.2.0/packaging-checks.json).
The update retains the app ID, prior signing certificate and quick-save
identity. It changes the manifest, Java launcher and native game library.

On the first board the new two-finger gesture moved the map. An upper
swipe switched objectives to the minimap. Inspect showed the Prince's
stats, then movement and command ranges and terrain information.
Deployment moved a unit to a different highlighted square. Selecting the
three-order card changed the upper description. Dropping it in Give Orders
returned to the board with three orders. Tapping the Prince advanced the
target prompt. Cancelling, cycling ready units, changing facing and
confirming movement worked. The tutorial reported the unit was used.
The replay used desktop core states and generated touch samples.
Physical Android verification and later missions remain open.

## Previous release 0.1.3

**0.1.3 addresses failed quick saves and occasional audio gaps.** The Razr
Fold session loaded the 8,192-byte cartridge save. All three quick-save
attempts failed because the launcher requested slot 0. The runtime accepts
slots 1–12. The new mobile save and load commands share slot 1.

The same session recorded 22 short audio reads and 19 refills. For this phone,
recovery could wait for 57,344 frames at 32,728 Hz. The new refill threshold
is 6,144 frames. The code extends short sections of audio only when needed
and keeps the same frame rate and input logic.

| Area | Evidence | Limit |
| --- | --- | --- |
| Execution | 73 ARM7/ARM9 banks compiled from the EU AB2P game, with a fallback interpreter. All 73 dispatch hashes match the manifest. | The last recorded campaign continuation still used the ARM9 interpreter for 19,314 instructions across 786 entries. This sample does not measure the entire game. |
| Progress | Earlier host session reached language selection, campaign, mission selection, tutorial and first board. The map scrolled during D-pad and stylus input. A core state was saved. | No complete campaign or multiplayer session. That state write does not establish that battery saves survive a phone restart. |
| Controls | Recompiled and passed 87 layout/input checks, SDL multitouch integration and the cached control rendering tests. | Verify physical folding, cover-screen transitions and resume while holding controls. |
| Quick save | An initially empty slot was detected. The real serializer wrote, restored, replaced and restored slot 1 with test data. Both processor states matched. | Host device stubs do not exercise the Android file system or a live battle. |
| Sound | In a synthetic slowdown at the reported sample rate, 87 short reads with direct output fell to zero with waveform overlap. | This test cannot establish audible quality or reproduce every scheduling stall. |
| Artifact | See the [0.1.3 packaging record](validation/v0.1.3/packaging-checks.json). | Android installation and device testing are pending. |

## Findings in priority order

1. **Protect installed data.** The old script could silently create a different
   key. The repository requires the original private signer and checks its
   fingerprint. The old checkpoint exporter could include the key and saves.
   The replacement exports committed files only. Keep the original backup private.
2. **Preserve quick saves.** The runner checks the exact build ID. Building the
   unpacked framework beneath a Git checkout could replace `3a57236-dirty` with
   the outer commit. The build limits Git discovery and checks the generated
   header. Confirm an existing quick save loads before relying on a rebuilt APK.
3. **Check sound during play.** Listen for stutter and for artifacts when
   the phone is busy. The five-second audio log tracks `extended_frames`
   separately from the `empty_pulls` counter. A rising first counter means the
   time adjustment is active. A rising second counter means audio still ran dry.
4. **Version label fixed in 0.1.2.** The setup screen previously displayed
   0.1.0 even on the audio update. It now reads the installed package version.
5. **Check save recovery.** The menu can export the 8 KiB game save but has
   no corresponding import action. Quick saves are separate. Do not uninstall
   the app to troubleshoot an update.

## Next device check

Install 0.2.0 over the existing installation. Open **Menu → Touch guide**.
Pan, inspect the same unit twice and cycle ready units. Verify that tapping
the upper screen and then folding or unfolding releases the previous input.
Try dragging a card with normal holds enabled. Use **Menu → Show original
DS controls** if a prompt behaves unexpectedly. During a mission, use
**Quick save**, move a unit, then choose **Load quick save**. Check the
position again after closing and reopening the app. Listen for audio cuts
during scrolling and combat.
If audio breaks up, use **MENU → Export runtime log** before relaunching.
The log is replaced on launch. Compare five-second `[mobile-audio]` lines
around the incident. Rising `empty_pulls` with a low `queued_ms` indicates
buffer starvation. Compare `emu_ms` with `present_ms` to identify long CPU
or drawing work. If the queue stays full, investigate output scheduling and
the Android audio path before increasing the reserve again.
