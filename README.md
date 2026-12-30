<p align="center">
  <img src="android/res/drawable-nodpi/prince_cover.webp" width="108" alt="Battles of Prince of Persia cover">
</p>

<h1 align="center">Battles of Prince of Persia</h1>
<p align="center"><strong>An unofficial Android port of the Nintendo DS turn-based strategy game</strong></p>
<p align="center">v0.2.7 &nbsp; · &nbsp; Android 9+ &nbsp; · &nbsp; ARM64 &nbsp; · &nbsp; Offline &nbsp; · &nbsp; Phones and foldables</p>

<p align="center">
  <a href="https://github.com/finalfade1/battles-of-prince-of-persia-android/releases"><img src="https://raw.githubusercontent.com/finalfade1/battles-of-prince-of-persia-android/apk-stats/downloads.svg" height="26" alt="APK downloads across public releases"></a>
  &nbsp;
  <a href="https://playported.com/ports/4657-battles-of-prince-of-persia/"><img src="https://playported.com/badge.svg" height="26" alt="Listed on PlayPorted"></a>
</p>

<p align="center">
  <a href="https://github.com/finalfade1/battles-of-prince-of-persia-android/releases/download/v0.2.7/Battles_of_Prince_of_Persia_v0.2.7.apk"><img src="docs/download.svg" alt="Download the Android APK, 30.3 MB" width="238"></a>
  &nbsp;
  <a href="https://ko-fi.com/finalfade1"><img src="docs/coffee.svg" alt="Buy FinalFade1 a coffee on Ko-fi" width="184"></a>
</p>
<p align="center"><strong>Bring your own legally obtained European AB2P .nds file.</strong><br>
The APK includes translated game code and cover art. You need the matching ROM to play.</p>
<p align="center">
  <a href="https://github.com/finalfade1/battles-of-prince-of-persia-android/releases/tag/v0.2.7">Release notes</a> &nbsp; · &nbsp;
  <a href="CONTROLS.md">Touch guide</a> &nbsp; · &nbsp;
  <a href="docs/BUILD.md">Build and verify</a> &nbsp; · &nbsp;
  <a href="https://github.com/finalfade1/battles-of-prince-of-persia-android/issues/new/choose">Report a bug</a>
</p>

Deploy your army, spend cards to give orders and choose when to attack. Drag a unit across the battlefield with one finger, then swipe the information panel to check its range. Both DS screens stay visible while you play.

[![Five screen sizes on an unfolded display, from Maximum bottom through Equal screens](docs/screen-sizes.png)](docs/screen-sizes.png)

*Desktop layout preview at 2232 × 2484. Tap the image for a closer look. The five layouts introduced in v0.2.2 remain available.*

## Install and play

1. Download [Battles_of_Prince_of_Persia_v0.2.7.apk](https://github.com/finalfade1/battles-of-prince-of-persia-android/releases/download/v0.2.7/Battles_of_Prince_of_Persia_v0.2.7.apk) on a 64-bit ARM Android phone or tablet.
2. Open the APK. If Android asks, allow installation from your browser or file manager. Choose **Install** or **Update**. **Keep your current installation** if you already play. Uninstalling can erase local saves.
3. On first launch, tap **Import game file** and choose your extracted European `.nds` file. Leave **Use touch controls** checked and tap **Play**. Subsequent launches go straight into the game.

<details>
<summary>Why was my game file rejected?</summary>

The app checks the exact size and SHA-256 on the device. Other regions, trimmed files, patched copies and ZIP archives fail this check. Renaming a file won't change its contents. The setup screen calls this the “supplied” file. You supply it yourself.

| Cartridge check | Expected value |
| --- | --- |
| Game code | AB2P (Europe) |
| File size | 33,554,432 bytes |
| SHA-256 | `1dfaff0e2a0f1308caecefaa3c87a45bca7029086b7f93de19d7323969a44e66` |

FreeBIOS and generated firmware handle startup. You don't need a separate retail BIOS or firmware dump. The first boot and mission loading can take time.

</details>

## Your first turn

| To do this | Use this control |
| --- | --- |
| Deploy or move | Drag a unit to a highlighted square, then confirm in the game. |
| Use a card | Tap to read it. Drag it to **Give Orders**, **Preview Effect** or **Play Effect**. |
| Pan the map | Drag with two fingers at normal zoom, or tap **Pan** and hold away from the center. |
| Check range or terrain | Hold a square or turn on **Inspect**. Tap the same unit again to cycle ranges. |
| Read the upper screen | Swipe to change pages. Tap to enlarge it and tap again to restore. |
| Find a ready unit | Tap **Next unit** while giving orders. |
| Zoom and reset | Pinch the board. Tap **Fit** to restore both panels and clear active tools. |

Turn off **Pan** or **Inspect** to resume normal taps. **Menu → Show original DS controls** brings back every button without restarting. Android Back opens the menu. Use the game's X to cancel an order.

### Tutorial hints and screen sizes

<img align="right" src="docs/tutorial.png" width="34%" alt="Desktop preview showing the touch hint for changing information pages">

When the tutorial asks for Left or Right on the D-pad, a message beside the game tells you to swipe the upper screen. Hints follow the lesson and disappear as you advance. You can hide them in **Menu**.

Choose **Menu → Screen size** in touch mode. Select **Maximum bottom** for the largest battlefield, **Standard** for the default split or **Equal screens** for matching panels. **Larger bottom** and **Balanced** fill the gaps.

Your choice survives restarts, rotation and folding. In wide landscape, the battlefield moves to the right. On narrow phones, adjacent presets may look alike.

[See all gestures and button combinations →](CONTROLS.md)

<br clear="right">

## Save your campaign

**Menu → Quick save** overwrites slot 1. **Load quick save** restores that snapshot, even after restarting. Keep using the game's regular save too. It is stored separately and quick saves depend on a compatible runtime. Open **Menu → Save backups** to export or import a quick save or export the regular game save. See [Controls](CONTROLS.md) for details.

## What changed in v0.2.7

Battle animations can run more smoothly on ARM64 phones. The runtime reuses decoded instructions while checking their address, mode and current bytes. A Razr Fold tester reported a significant improvement. Performance varies by device and battle.

Classic audio is the default. Your existing audio choice carries over. Install over your existing copy to retain app data. Use **Menu → Save backups** where available before updating.

## What changed in v0.2.3.1

The new launcher icon shows two cards and an hourglass. Gameplay is unchanged. Install the update over v0.2.3 without uninstalling.

## What changed in v0.2.3

This update addresses a faint alternating brightness on both screens. In a [48-frame desktop test](validation/v0.2.3/readback.json), stationary pixels stayed stable on both panels across all five layouts. Confirmation on physical devices is still welcome.

Earlier builds ran on a Motorola Razr Fold. Checks cover the first campaign board, touch gestures, 37 lessons and 116 English tutorial pages. Full campaign completion, multiplayer and every Android device remain unverified. See the [test results and limitations](REVIEW.md).

[Report a problem](https://github.com/finalfade1/battles-of-prince-of-persia-android/issues/new/choose) with your device, Android version, layout and the steps that reproduce it. For audio issues, choose **Menu → Export runtime log** before relaunching. Share only relevant lines after removing personal information. Please keep ROMs, saves and download links out of issues.

## How it runs

The port uses [ndsrecomp](https://github.com/RetroPortingToolKit/ndsrecomp) to translate ARM7 and ARM9 instructions into C and compile them for Android. The runtime uses 73 banks of translated code and falls back to an interpreter for uncovered instructions. This hybrid approach still reads game data from your own cartridge image.

Development included AI assistance with code, tests and documentation. The [build guide](docs/BUILD.md) covers the source archives, tests and release fingerprints. See [credits and licenses](NOTICE.md) for ndsrecomp, melonDS, SDL, FreeBIOS and the other dependencies.

## Support

If you enjoyed playing, [buy FinalFade1 a coffee on Ko-fi](https://ko-fi.com/finalfade1). Tips are optional. The download and all features are free.

This is an independent fan project unaffiliated with Ubisoft or Nintendo. The game, artwork and trademarks belong to their respective owners. No cartridge image is included or provided here.
