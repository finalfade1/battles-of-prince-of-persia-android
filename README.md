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

Version 0.1.2 (code 3) uses the supplied cover as an adaptive icon. The setup
screen reads the installed version. The native game and SDL libraries are
identical to the 0.1.1 audio build. The update uses the original certificate.
Install over the previous version to retain game data. Do not uninstall.
See [verification results](validation/v0.1.2/packaging-checks.json).

Install the separately stored `Battles_of_Prince_of_Persia_v0.1.2.apk` on an arm64 phone
running Android 9 or later. Choose the supplied `.nds` file once. The import
checks its size and SHA-256, stores it privately, and immediately starts the
game. Later app launches open the game directly.

Version 0.1.1 is an audio update for the user's report of extremely choppy
sound in 0.1.0. Install over the existing app to retain its imported game,
game saves, quick saves and display preference.

The Android audio queue now keeps about 250 ms in steady state, or four
complete output callbacks when the device uses larger blocks. Pause/resume
and state-load refills use a larger reserve. An underrun pauses playback,
raises the bounded reserve, and refills before resuming. The game feeds
audio before drawing and performs its pacing sleep after drawing. When
the queue is low, it skips at most two drawing passes in succession while
continuing every guest frame and input sample. Healthy queues display every
frame. The control artwork is cached until held buttons or layout change.

The runtime log records five-second audio and timing summaries. Tap
**MENU → Export runtime log** to export it after reproducing a problem.
These changes passed host buffer-policy and production SDL rendering/input
checks. On December 19, 2026, the user confirmed smooth audio on the Razr Fold.

The expected image is 33,554,432 bytes:

- SHA-256: `1dfaff0e2a0f1308caecefaa3c87a45bca7029086b7f93de19d7323969a44e66`
- SHA-1: `0479d4a27a41987942ee90dc954d85832f4eac93`

The APK does not package the complete cartridge or a retail BIOS/firmware
dump. FreeBIOS and generated firmware support direct cartridge boot.
The game's initial loading and later mission-loading screens can take time.

## Foldable display and controls

Big-screen mode defaults on. Both screens retain the DS 4:3 shape. On the
open display, the D-pad, A/B/X/Y, L/R, START and SELECT sit in black margins
beside the bottom touchscreen. Narrow cover displays put controls below
the screens. Folding, rotation, density changes and window resizing update
the layout without restarting the game. Resizing releases held contacts.

The lower display accepts stylus taps and drags; button contacts can be held
at the same time. A small, faint `finalfade1` credit stays outside the game.
Tap **MENU**, or press Android Back, to toggle the saved display mode, quick
save/load, export the game save or runtime log, or exit.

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
Version 0.1.0 installed and played with severe audio stutter. Version
**0.1.1-audio** is now the working baseline on the Razr Fold. Verify
fold transitions, sustained play and save recovery separately. Original
packaging reports reflect the earlier build date. See `validation/summary.json`
for the latest device feedback.

## Launcher-only updates

The launcher workflow builds an unsigned Android shell. To run the same step
locally with Android SDK 35, Build Tools 35.0.0, JDK 17 and the SDK root in
`ANDROID_HOME`, run `bash tools/build_launcher.sh`. Use the original private
signing environment described below. Assemble the installable update locally.

```sh
python3 tools/assemble_update.py \
  --baseline /path/to/Battles_of_Prince_of_Persia_v0.1.1_audio.apk \
  --launcher build/launcher-unsigned.apk \
  --apksigner-jar "$ANDROID_HOME/build-tools/35.0.0/lib/apksigner.jar" \
  --output dist/Battles_of_Prince_of_Persia_v0.1.2.apk
```

The original runtime version in build.sh and provenance.json identifies the
unchanged native baseline. See the versioned report above for this APK.

## Rebuild

The Android launcher, native controls, audio policy, patch and tests are tracked
as ordinary files. The generated C sources and patched dependencies are in
two checksummed archives under `sources/`. Use Linux with Bash, GNU tar,
XZ, Python 3.11+, a C++17 compiler and the SDL2 runtime for the host tests.

```sh
bash tools/unpack.sh
bash tools/test_host.sh
```

Unpacking preserves existing directories. The generated and vendor trees are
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
