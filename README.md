# Quick Draw Rearm - Instant Smart Equip and Bow Switch

*Files, DLL and log keep the short name **Rearm** (Rearm.dll, Rearm.ini, Rearm.log).*

An SKSE plugin for Skyrim Special Edition / Anniversary Edition: **press the Ready Weapon key (R) with empty hands and your weapons are back at once** after a disarm, a knockdown or anything else that took them out of your hands. No menus.

## What it does

- **Look up and press R: bow and arrows at once.** Looking up (the centre of the screen 25 degrees or more above level, first or third person; Rearm.ini fLookUpDegrees), pressing R equips your best bow and your best arrows at once, whatever is in your hands (sword, spells, shield or nothing), and draws the bow, so you can shoot flying enemies right away. Never Mephala's arrows or "Last Chance" arrows. With a bow or crossbow already in your hand, R draws and sheathes as always and nothing is swapped. No bow carried: R works as below.
- **Remembers your loadout.** Every time you equip a weapon, a shield, ammo or a spell in a hand, Rearm remembers it. The loadout is kept in your save (SKSE co-save).
- **Empty hands: press R, no waiting** (looking level or down). With nothing in your hands (no weapon, shield, spell or scroll; bare fists or only a torch count as empty), pressing R equips at once: your remembered weapons when you still carry one of them, otherwise the choice by where you look (below). The weapons are drawn.
- **Something in your hands:** a tap of R draws and sheathes as always. **Hold R for 3 seconds** to rearm by where you look:
  - looking up (fLookUpDegrees, 25 degrees or more above level): your best bow and your best arrows (never Mephala's arrows or "Last Chance" arrows);
  - looking level or down: your two best one-handed weapons, one in each hand; with only one, that one;
  - nothing of that kind carried: the remembered loadout.
- **Nothing remembered yet:** the most powerful weapon you carry, with your best shield when it is one-handed.
- Never in menus, dialogue, while the game has the fighting controls switched off, or in an OStim scene.
- **Picks up a disarmed weapon** lying on the ground near you (within about 25 m; your own or unowned items only, never someone else's).
- **Finds a replacement** when an item is gone (sold, dropped far away, broken by a mod): the most powerful item of the same kind you carry. A weapon of the same type (sword, greatsword, bow, ...) with the highest damage, your best shield, the strongest arrows or bolts. Spells you still know are equipped again.
- **Picks the right copy** of an item when you carry several: the one with the same enchantment and tempering.
- A short notice tells you what was equipped, what was replaced and what could not be found.

## Settings

`Data\SKSE\Plugins\Rearm.ini`:

| Setting | Default | Meaning |
|---|---|---|
| fHoldSeconds | 3.0 | seconds to hold the Ready Weapon key when something is already in your hands (empty hands: no wait) |
| fPickUpRange | 1750 | how close a dropped weapon must be to be picked up (game units, 1750 = about 25 m; 0 = never) |
| bNotify | 1 | show what was equipped |
| bDrawAfter | 1 | draw the weapons after rearming |
| fLookUpDegrees | 25 | how far above level (degrees) the view must point to count as looking up |
| bInstantOnlyInCombat | 0 | 1 = pressing R equips at once only in combat; out of combat a tap of R is the game's own (empty hands stay empty). Holding R still rearms at any time |
| sHotkey | (empty) | the key the mod uses, by name (G, F5, Mouse4, GamepadLB, ...; the names are in the INI). Empty = the game's Ready Weapon key. With a key here, the Ready Weapon key works as in the normal game |

By default the key is the game's own Ready Weapon key, so a remapped key works too.

## Requirements

- SKSE64
- Address Library for SKSE Plugins

## Building

CommonLibSSE-NG, CMake and vcpkg (Visual Studio 2022):

```
cmake --preset vs2022-windows
cmake --build build --config Release
```

The DLL ends up in `build\Release\`.

## Releasing

Releases are uploaded to Nexus (mod 206214, main file "Quick Draw Rearm") by `.github/workflows/nexus-upload.yml`. Nothing is built on GitHub: the zip is the one built on Tony's PC.

1. Put the new version number (whole numbers: 6, 7, ...) in `VERSION`.
2. Add `dist/QuickDrawRearm-<N>.zip` (SKSE/Plugins/Rearm.dll, SKSE/Plugins/Rearm.ini, Rearm_GPL-3.0.txt) and `dist/QuickDrawRearm-<N>-changelog.txt`.
3. Push to main. The workflow makes the GitHub release `v<N>` and uploads the zip to Nexus as the new version of the main file. A version that already has a GitHub release is skipped, so nothing is uploaded twice (version 5 was uploaded by hand; the first automatic upload is 6). Needs the `NEXUSMODS_API_KEY` secret in the `nexus` environment; without it the run stops with a notice.

Manual fallback: Actions tab -> "Upload to Nexus Mods" -> Run workflow.

## Author

tonycubed2

<!-- gpl-notice -->
## License and copyright

Copyright (C) 2026 tonycubed2

Rearm is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details: `LICENSE` in this repository, or https://www.gnu.org/licenses/gpl-3.0.html.

It is built with CommonLibSSE NG, which is licensed under GPL-3.0-or-later WITH the Modding Exception AND the GPL-3.0 Linking Exception (with Corresponding Source), so the plugin is distributed under GPL-3.0. Its complete source code is this repository: https://github.com/Tonycubed2/Rearm
