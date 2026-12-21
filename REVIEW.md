# Battles of Prince of Persia for Android

## Android 0.2.6 test build

The 0.2.5 phone session sounded smoother after switching to Classic.
Classic now applies when no preference has been saved. The callback
and queue policy are unchanged from 0.2.5. Natural remains selectable.

The session loaded slot 1 and later saved it successfully. Loading a
snapshot deliberately detaches the running session from the cartridge
file on disk. Exporting that file could therefore return older progress.
The [backup menu](CONTROLS.md#keeping-a-campaign-safe) can now export a
full snapshot or the live cartridge data. It also supports loading a
compatible snapshot and returning to the pre-import position. These
operations leave slot 1 untouched.

The [host tests](validation/v0.2.6/host-tests.txt) use synthetic processor
state and cartridge data. They cover restoration, invalid imports, file
transfers and audio output. The [package checks](validation/v0.2.6/packaging-checks.json)
compare the signing certificate and runtime identity with the previous build.

On Android, first export slot 1 and load the existing quick save. Back up
a recognizable position, move to another screen, then import that file.
Check both the imported position and Restore pre-import position before
overwriting slot 1. Listen during sustained play and after resuming from
the file picker. Device testing is pending.

## Android 0.2.5 test build

The 0.2.4 phone test produced audible warbling and slower music. Over
55 logging intervals, the callback added 907,509 stereo frames, equivalent
to 27.7 seconds at 32,728 Hz. The previous session added about four seconds
in its first 55 intervals. Scenes and timing differed between the sessions.
The synthetic 0.2.4 queue test counted shortages and missed this regression.

**Natural** disables time stretching. It always takes the regular stereo
copy path, including normal zero-fill if insufficient audio is available.
**Classic** selects the v0.2.3 overlap algorithm. Both modes restore
the earlier queue recovery and threaded 2D renderer. The runtime also
binds internal function calls locally at link time to reduce dispatch
overhead. There is no measured device speedup yet.

The [host tests](validation/v0.2.5/host-tests.txt) cover both modes.
A separate host harness exercised the SDL2 callback with synthetic stereo
input, buffer wrap and short reads. It compared Natural to direct copy and
Classic to the 0.2.3 algorithm. The [package checks](validation/v0.2.5/packaging-checks.json)
track the signed build. Actual listening and sustained play on Android
remain unverified.

## Android 0.2.4 test build

The long session on a Razr Fold logged 112 short audio pulls, 82 refills
and 7,156 skipped draws. In the first and last 60 active samples the
median emulation cost rose from 14.02 to 18.79 ms per frame. Presentation
took 0.52 and 0.58 ms respectively. The DS frame budget is about 16.7 ms.
The log cannot distinguish temperature limits from a busier game scene.

This build draws the native 2D scanlines inline to reduce worker wakeups.
The 3D renderer stays threaded. On the observed 32,728 Hz device, the audio
pacing target stays at 8,192 stereo frames (~250 ms) after a stall. A short
pull now requires 4,096 frames (~125 ms) to resume. A deliberate pause or
load still uses the full starting reserve. The game skips a draw only below
two device pulls and never skips more than two consecutive draws.

When the queue is low, the stereo overlap algorithm can extend a block
earlier and by a larger amount. One DS frame of audio can cover an isolated
1,024-frame request. Sustained stretching can sound repetitive, and a
complete stop in audio production can still cause a gap.

### Checks and limitations

The [host checks](validation/v0.2.4/host-tests.txt) include stereo ring wrap,
short inputs, alternating 41 and 50 FPS production, controls, rendering and
slot 1 state restoration. See [package checks](validation/v0.2.4/packaging-checks.json)
for the signed test build and its source revision.

A separate queue simulation used the same 241 active samples (playing,
above 30 FPS), each modeled as five seconds of constant production at the
reported rate. With synthetic stereo audio and regular 1,024-frame pulls,
the previous policy had 43 short pulls and this version had zero. This
model omits irregular callback timing, pauses, within-window stalls and
device heat. It cannot predict how the game will sound on a phone.

For a physical test, install over the existing app, play for at least
25 minutes and use **Menu → Export runtime log** before restarting.
Android 10 and newer can report changes in thermal severity, sampled
every 15 seconds while the activity is resumed. Only the last 128 changes
are kept in memory. They are appended to manual runtime log exports only.
The values describe Android's thermal status, not degrees. Remove device
identifiers and paths before posting any excerpts publicly.

## Android 0.2.3

At deployment, the upper and lower panels pulsed in opposite directions.
The effect was present in 48 consecutive source frames before Android scaling.
A stationary upper-panel pixel alternated between RGB (239, 215, 134)
and (235, 211, 130). Both have the same high five bits in each channel.
The supplied phone log also showed 622 skipped draws and 12 empty audio
pulls by the last sample. Timing counters alone cannot identify changes in
brightness. This update leaves the audio and pacing policy unchanged.

For the native 256 × 192 panels, the upload step now expands each five-bit
channel to the full display range. Both encodings give the same result.
The tradeoff is that changes confined to the sixth bit of a channel are
lost, including intermediate shades in some gradients. Frames are processed
individually, with no blending or changes to game memory, touch or saves.

[Desktop readback](validation/v0.2.3/readback.json) sampled both panels at
every source pixel center while cycling through all five presets. The first
pair had 49,140 changed upper pixels and 48,747 changed lower pixels before
correction. Afterward the counts were zero and 97. Across all 48 frames,
every source change visible at five bits per channel was retained, and all
pairs with matching five-bit colors displayed identically. The SDL software
renderer cannot confirm actual Razr Fold display behavior.
See [host tests](validation/v0.2.3/host-tests.txt) and the
[signed package record](validation/v0.2.3/packaging-checks.json).

## Android 0.2.2

The player confirmed 0.2.1 was working on the Razr Fold. Standard keeps
that layout. The new [size presets](CONTROLS.md#screen-size) affect only
touch mode. They share the same renderer geometry for both display and pen
input. The app stores the selection in Android preferences independently
of game saves. No audio or save code changed.

[Host tests](validation/v0.2.2/host-tests.txt) checked 115,520 preset layouts
at four densities and 9,610 hint placements including temporary upper focus.
SDL input tests switch sizes, tap the smaller board, run Fit, and tap the
edge of the restored battlefield. A desktop comparison found identical
panel, control area, hint and watermark bounds across 92,416 combinations
with the 0.2.1 and 0.2.2 default settings. The menu callback simulation
with host stand-ins for Android dialogs and preferences covered cancellation,
restoring the selection, pause and resume, and both save commands.
See the [signed package record](validation/v0.2.2/packaging-checks.json).
The new menu still needs an on-device check.

## Android 0.2.1

On the 2232 × 2484 portrait test layout at 3× density with no cutout,
the upper screen grew from 857 × 643 to 968 × 726. The battlefield went
from 2047 × 1536 to 1936 × 1452. Both retain the original proportions.
On the 1080 × 2520 cover layout both screens already use the available
width. The hint occupies free space beside or above the game. Its
appearance and dismissal leave the touch coordinates in place.

The AB2P reader checks the active lesson panel and line position on the
game thread. Android receives a lesson/page number and safe display bounds.
The reader resolves the panel again after a state load. It does not modify
the game or save data. The messages are in English. Other languages can
break pages at different lines and have not been checked.

[Host tests](validation/v0.2.1/host-tests.txt) cover message availability
on 116 English pages across 37 lessons, invalid pointers, panel dismissal,
1,922 layouts, gestures, audio and save replacement. A separate desktop
campaign replay ran 3,452 frames. All 65 captured game images matched the
0.2.0 references byte for byte. The reader tracked information pages,
inspection, deployment, orders, movement and facing, and cleared between
lessons. This comparison covers the underlying game images. The Android
overlay still needs a physical device check. See the
[signed package record](validation/v0.2.1/packaging-checks.json).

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

Install 0.2.3 over the existing installation. Leave a battlefield stationary
for ten seconds and watch the upper parchment and lower grass. Pan across
the map and check for trails or jumps. Confirm that the preferred size
is still selected after loading a quick save.

If audio breaks up, use **MENU → Export runtime log** before relaunching.
The log is replaced on launch. Compare five-second `[mobile-audio]` lines
around the incident. Rising `empty_pulls` with a low `queued_ms` indicates
buffer starvation. Compare `emu_ms` with `present_ms` to identify long CPU
or drawing work. If the queue stays full, investigate output scheduling and
the Android audio path before increasing the reserve again.
