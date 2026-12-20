# Battles of Prince of Persia — Android personal build

This project builds an arm64 Android APK for the exact supplied European
Nintendo DS image, game code **AB2P**. It uses ndsrecomp 0.6.10 to translate
ARM9/ARM7 instructions into C and compile them into native Android code.
Additional banks come from code the game decompresses and copies into RAM.
Every RAM bank checks the current guest bytes before dispatch. The Tier 3
interpreter remains available for code absent from those banks. This is a
hybrid static recompilation, not a complete source decompilation or a
static-only port.

See [the project review](REVIEW.md) for verified results and open issues.
Keep this repository private. The translated game code is specific to AB2P.

## Install and play

Install `Battles_of_Prince_of_Persia_v0.2.3.apk` (version code 8) over
the installed app. Keep the existing installation and its private game data.
For a first install, choose the matching AB2P file once. The app verifies its
size and SHA-256 before starting the game.

Version 0.2.3 corrects the alternating brightness visible on the battlefield.
The renderer displays matching five-bit colors at a consistent brightness
on both screens. This happens automatically, including after a quick load.
Your chosen screen size, touch settings and save paths stay the same.

**MENU → Quick save** writes slot 1. Each successful save replaces the previous
quick save. **MENU → Load quick save** restores the same slot, including after
a restart. The ordinary cartridge save is separate. On 0.1.2, slot 0 was
rejected before it could write a snapshot, so those attempts cannot be loaded.

Version 0.1.3 also changes Android audio recovery. With the reported 1,024-frame
callbacks, the target starts at roughly 250 ms and tops out at 375 ms. When
the queue runs low, the callback overlaps similar sections of the stereo
waveform to bridge short shortages. Healthy queues still copy samples directly.
If playback runs dry, the restart threshold is now about 188 ms of buffered
audio. This measures audio content, not the wall time to produce it.

The app retains the adaptive cover icon and installed version display from
0.1.2. See [packaging checks](validation/v0.2.3/packaging-checks.json).

The runtime log records five-second audio and timing summaries. Tap
**MENU → Export runtime log** to export it after reproducing a problem.
The log is replaced on the next launch. Export it during the affected session.

The expected image is 33,554,432 bytes:

- SHA-256: `1dfaff0e2a0f1308caecefaa3c87a45bca7029086b7f93de19d7323969a44e66`
- SHA-1: `0479d4a27a41987942ee90dc954d85832f4eac93`

The APK does not package the complete cartridge or a retail BIOS/firmware
dump. FreeBIOS and generated firmware support direct cartridge boot.
The game's initial loading and later mission-loading screens can take time.

## Foldable display and controls

Touch controls are on by default. The lower screen gets extra space on the
open display. Both panels keep their 4:3 shape. On a wide landscape display,
the information screen sits to the left. The larger play area scales the
original pixels. It does not extend the field of view.

Choose **Menu → Screen size** in touch mode to adjust both panels. The
five choices run from Maximum bottom to Equal screens. Standard keeps the
0.2.1 split. The app remembers one choice across restarts, rotations and
folding. On narrow displays two settings may fit the same screen sizes.
Tap **Fit** to undo temporary zoom and return to the chosen split.

Tap the upper panel to enlarge or restore it. In touch mode, the game's tutorial
also shows an English touch hint outside the game panels. Advance the lesson
as usual. The hint follows the page and clears automatically. **Menu → Hide
tutorial touch hints** turns these messages off until you re-enable them.

| What you want to do | Touch control |
| --- | --- |
| Navigate, deploy or issue an order | Tap or drag on the play area. Use the game's confirmation and cancel icons. |
| Read or play a card | Tap to select. Drag to Give Orders, Preview Effect or Play Effect when available. |
| Scroll the map | At normal zoom, put two fingers down together and drag. Hold the offset to keep scrolling. |
| Scroll one-handed | Tap Pan, then hold in the desired direction away from center. Tap Pan again to finish. |
| Check terrain or unit details | Hold still for 440 ms, or enable Inspect and tap. |
| Cycle movement, command or missile ranges | Leave Inspect highlighted and tap the same unit again. |
| Change information pages | Swipe left or right on the information screen. |
| Select the next ready unit | Tap Next unit when giving orders. |
| Read small text | Tap the info panel to enlarge. On equal-size screens drag the magnified panel to read it. Tap again to restore. |
| Magnify the board | Pinch the play area. Two fingers reposition a magnified view. Tap Fit to reset both panels and clear tools. |
| Save, load, change controls or read help | Tap Menu or use Android Back. |

Turn off the highlighted tool before playing normally. For holding cards
still, choose **Menu → Use normal holds for cards**. Inspect remains available.
Select **Menu → Show original DS controls** to restore the full button layout.
See [the control audit](CONTROLS.md) for game-specific combinations and test limits.

Game saves use an 8,192-byte EEPROM, matching melonDS's AB2P database entry
(`0x50324241`, type 2). Quick saves store the full core state separately.
Game saves flush on pause and exit. Quick saves check the game and runtime
build identity before loading. They are not automatically loaded on launch.

## Validation limits

One campaign was started and continued from a saved core state while adding
native banks. Language selection, campaign scenes, mission selection and
the first campaign board rendered successfully. Touch input advanced the
game's own menus and tutorial; simultaneous D-pad and stylus input scrolled
the mission map with the final native bank set. The runtime produced nonzero audio samples.
No multiplayer session or complete campaign walkthrough was performed.

The production geometry/input code passed 87 checks, plus an SDL finger-event
integration check for buttons, simultaneous stylus input, short taps and
inset changes. The presentation harness rendered the actual DS frame at
2232×2484 and 1080×2520. These are host layout previews, not phone screenshots.

The APK's signature, launcher, arm64 libraries, required JNI exports and
16 KiB ELF alignment are checked during packaging.
The Razr Fold played 0.1.2 well overall, but quick saves failed and there
were intermittent audio cuts. The 0.1.3 tests use the real serializer with
synthetic device state and simulated audio data. Confirm the change on the
phone before relying on quick saves. See `validation/summary.json`.

## Assemble separate builds

The launcher and arm64 workflows compile separate unsigned components. Download
the two matching artifacts, extract the launcher to `build/` and the native
libraries plus build ID header to `build/runtime/`. Use the original private
signing environment described below. The signed 0.1.1 baseline is used to
check the certificate, asset data and library inventory. The new engine comes
from the arm64 workflow.

```sh
python3 tools/assemble_update.py \
  --baseline /path/to/Battles_of_Prince_of_Persia_v0.1.1_audio.apk \
  --runtime build/runtime --launcher build/launcher-unsigned.apk \
  --apksigner-jar "$ANDROID_HOME/build-tools/35.0.0/lib/apksigner.jar" \
  --output dist/Battles_of_Prince_of_Persia_v0.2.3.apk
```

## Rebuild

The Android launcher, native controls, audio policy, patch and tests are tracked
as ordinary files. The generated C sources and patched dependencies are in
two checksummed archives under `sources/`. Use Linux with Bash, GNU tar,
XZ, patch, Python 3.11+, a C++20 compiler and the SDL2 runtime for the host tests.

```sh
bash tools/unpack.sh
bash tools/test_host.sh
bash tools/test_save.sh
```

Unpacking applies `patches/mobile-013.patch` and then `patches/mobile-023.patch`
on top of the archived Android sources. The generated and vendor trees are
ignored by Git. Record future changes to those trees in patches and refresh the
source archives and hashes before committing. The raw captures, personal states,
cartridge, APK and credentials stay in the separate original checkpoint or in
private storage. The existing banks suffice to rebuild without the raw captures.
The optional bank regeneration scripts need the original private capture inputs.

For an update, use the original keystore with alias `personal`. Set
`BPOP_KEYSTORE` to its absolute path and supply `BPOP_STORE_PASS` in the local
environment. Set `BPOP_KEY_PASS` only if it differs. Do not commit these values.
The packager checks the signer against the original certificate and stops if
the key is missing or different. The build also checks the original quick-save
ID. Reassess this ID whenever the core state format changes.

Required tools: Python 3.11+, CMake 3.20+, Ninja, JDK 17, Android NDK r27b,
SDK Android 35 `android.jar`, and SDK Build Tools 35.0.0. No Gradle download is
required. For example:

```sh
export ANDROID_NDK_ROOT=/path/to/android-ndk-r27b
export ANDROID_BUILD_TOOLS=/path/to/android-sdk/build-tools/35.0.0
export ANDROID_JAR=/path/to/android-sdk/platforms/android-35/android.jar
export JAVA_HOME=/path/to/jdk-17
bash build.sh
```

The pinned source revisions and checksums are in `provenance.json`. The
runtime patches are in `patches/ndsrecomp-android.patch`. The native runner
links GPL-covered melonDS device code; dependency license texts and matching
sources are included. The recompiler and other project portions retain their
respective upstream licenses. See `NOTICE.md` and dependency notices.
