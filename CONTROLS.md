# Controls for Battles of Prince of Persia 0.2.6

## Audio

Open **Menu → Audio** from either control layout. The selection takes
effect when play resumes, and Android remembers it between sessions.

- **Classic** (default) smooths short dips using the same setting as
  v0.2.3. It can make music waver when audio runs low.
- **Natural** plays each original sample once at its original rate.
  If the phone falls behind, a brief gap can occur.

An explicit choice carries over when updating the app.

## Keeping a campaign safe

Use **Menu → Quick save** to overwrite slot 1 and **Load quick save**
to resume it. Choose **Menu → Save backups** to use Android's file picker.
Keep a copy outside the app before changing phones or uninstalling.

| Option | What it does |
| --- | --- |
| Back up current position | Saves exactly where you paused to a new `.nss` file, leaving slot 1 alone. |
| Export quick save | Copies your last slot 1 snapshot, even if you're now elsewhere in the game. |
| Import quick save | Loads a compatible `.nss` from a trusted source. Use Quick save afterward to keep this position in slot 1. |
| Restore pre-import position | Returns to where you were before the most recent successful import. This discards unsaved play after that import. |
| Export in-game save | Copies the current 8 KiB cartridge data to a `.sav` file. It contains only progress saved by the game's own save feature. |

Only one pre-import position is retained on the device. A failed validation
leaves that position and slot 1 intact. Snapshots require a matching game
and runtime identity. The app imports `.nss` files only. After loading a
snapshot the runtime protects the existing cartridge file from being
overwritten by older progress. Keep using Quick save or back up your current
position before quitting that session.

## How to play

Start with both Pan and Inspect unlit. Touch the lower screen to make
selections. The upper panel displays the game's own information and battle
animations. Its gestures control the Android view or send page changes.
On a wide display these panels sit side by side, with play on the right.

The **Touch** message follows the active tutorial page. For example, when
the game asks for Left or Right on the Control Pad, swipe the upper panel.
When the game teaches the shoulder buttons, use Inspect and tap the map.
There is no extra confirmation. Use **Menu → Hide tutorial touch hints** or
**Menu → Show tutorial touch hints** to change the saved setting. The
original DS control layout always hides these messages.

| Game situation | Action in touch mode | Input sent to the game |
| --- | --- | --- |
| Language, profile, campaign, mission, deck and tutorial pages | Tap the on-screen choices. Use Pan on scrollable maps or lists that require the map modifier. | Stylus or Up with stylus |
| Map and minimap | Place two fingers together on the board and drag in parallel. Hold the offset for continuous movement. For direct control, tap Pan and hold on the desired side of the map. Distance from center affects speed. | Up with stylus |
| Objectives, minimap and extra info | Swipe the upper panel left for the next page, right for the prior page. Close the upper magnifier first. | Right or Left |
| Unit and terrain details | Long press a square, or enable Inspect and tap. | L with stylus |
| Movement, command, shooting and other available ranges | Keep Inspect active and tap the same unit again. Swipe the upper panel for more details. | Held L across separate taps, optionally Left or Right |
| Deployment | Drag a unit to a valid highlighted square, then use the check mark. Near an edge the game may scroll as you drag. | Stylus drag, lift and tap |
| Card information and deck management | Tap a card. For long stationary holds use Menu → Use normal holds for cards. Drag cards to the visible destination. | Stylus |
| Spend a card | Drag to Give Orders, Preview Effect or Play Effect. Use available targets, discard and confirmation icons as prompted. | Stylus drag and taps |
| Next eligible unit | Tap Next unit during orders. | Down |
| Movement, staying and retreat | Tap a unit and destination or drag it. Complete with the appropriate on-screen action. | Stylus |
| Facing, melee, ranged fire and targeting | Use the game's facing, attack and shoot icons and eligible targets. Terrain, zone of control and unit state can restrict choices. | Stylus |
| Cancel a partial order | Tap the in-game X. Android Back opens the app menu. | Stylus |
| Pass, end turn, discard or acknowledge a player change | Tap the corresponding in-game prompt. No gesture automatically ends a turn. | Stylus |
| Other button prompts or special combinations | Menu → Show original DS controls. Both layouts share the same running session. | All four directions, A, B, X, Y, L, R, Start, Select and stylus |

The game's own English tutorial and help strings in the supplied AB2P copy
were the primary references. The shoulder buttons provide alternate inspection
inputs. Touch mode uses L. The tutorial gave no independent requirement for a
dedicated Start, Select or face-button action. All twelve key bits remain
available in the original layout for unusual prompts and combinations.

## Screen size

Tap **Menu → Screen size** and select a preset to resume with the new split.
The checked row is the saved setting. Cancel keeps the previous setting.
Here are the panel widths on a 2232 × 2484 unfolded portrait layout at
3× density with no cutout. Both screens retain their 4:3 proportions.

| Preset | Upper panel | Battlefield |
| --- | ---: | ---: |
| Maximum bottom | 744 px | 2160 px |
| Larger bottom | 856 px | 2048 px |
| Standard (default) | 968 px | 1936 px |
| Balanced | 1210 px | 1694 px |
| Equal screens | 1336 px | 1336 px |

Changing the split resets temporary zoom, Pan and Inspect. Tap **Fit** at
any time to return to the saved split. The preset adapts to available space.
On the tall cover display the battlefield already spans the available width.
The two larger presets reduce the upper screen there. Standard, Balanced
and Equal screens can look identical. In wide landscape the battlefield
is on the right. The original DS controls retain their existing layout.

## Gestures and their limits

- Tap the upper panel to enlarge it or return to battle. When both panels
  already span the available width, tap toggles a movable magnifier instead.
- Pinch the lower panel to scale it. A two-finger drag while zoomed moves the
  viewport. Fit resets zoom and layout. Pan moves the in-game map directly.
- Start two-finger gestures together, before a single-finger drag or long
  press takes effect. Once the pen is down the game owns that drag. A second
  finger cannot undo a selection the game has already received.
- Pan and Inspect are latched tools. Tap the highlighted tool again or use
  Fit to return to normal play. Turn them off before pinching or dragging cards.
- Long press starts inspection after 440 ms. Start moving promptly to drag
  a card or unit. The normal-hold option keeps Inspect available on the toolbar.
- Toolbar taps request system haptic feedback. There is no game-state
  detection that would identify a successful attack or selection.
- No network or multiplayer feature is added. The app only opens a document
  you select for backup or import.

## Evidence and remaining checks

Host tests cover gesture timing, tap and drag coordinates, key lead and
release, two-finger capture, range cycling inputs, magnification, page swipes,
resizes, lost focus and switching back to the original controls. The SDL
tests use a software renderer. The separate campaign replay feeds the
gesture engine's key and pen samples into the desktop runner using the
supplied game and a private tutorial state. It does not simulate Android's
event delivery, phone audio or the actual fold sensor.

The campaign replay confirmed map movement, objectives to minimap, Prince
and terrain details, movement to command range, placement, card selection,
a three-order drop, selecting a unit, cancelling, cycling ready units,
changing facing and completing a move.
Later campaign rules, every card effect, ranged combat, deck editing,
multiplayer and physical-device behavior still need gameplay coverage.
