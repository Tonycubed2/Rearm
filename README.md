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

## Enhanced Mode (version 7, off by default)

Turn it on in game: **F1 > Quick Draw Rearm > Settings > Enhanced Mode** (needs SKSE Menu Framework), or `bEnhancedMode=1` in Rearm.ini. Off, the mod works exactly as version 6.

It remembers your **last 5 weapon sets**: both hands and the ammo, kept in your save. In combat:

| The key (R) | What happens |
|---|---|
| Tap, weapons put away | they are drawn, as always |
| Tap, weapons out | the next one, **by type** (default): your last set of the next kind, melee > ranged > magic > melee ... |
| | or **through your last 5 sets**, one after another (iSwitchMode=1, or the choice on the settings page) |
| Double tap | skips one |
| Hold 1 second | weapons away (also out of combat) |
| Tap or hold with empty hands | rearms you, as above |
| Look up and tap | bow and arrows at once, as above |
| **Hold Delete and tap** | takes the weapon set in your hands off the list, in and out of combat |

- **Take a set off the list:** hold Delete (sRemoveKey) and tap the key, or press **Remove** beside the set on the settings page. A notice says what went and how many are left.
  - The weapons stay in your hands. The next tap goes to the set that would have come next, and with empty hands R brings your most recent remaining set.
  - It works for the only bow or spell set, too. The set comes back only when you equip it again yourself; menus, loading and the mod itself do not bring it back.
- Out of combat a tap of R is the game's own, unless **Switch outside combat too** is ticked (bSwitchOutsideCombat, off by default): then it switches exactly as in combat. Not while you sit or lie.
- Through the sets: the order stays the same while you switch. Equip something yourself and it becomes the first one. Sets you can no longer equip are skipped.
- A weapon that breaks in a fight (Loot and Degradation, for example): what ends up in your hand then is not taken for a new set.
- **A weapon or shield that breaks in your hand is replaced at once**, without a key, in and out of combat (bReplaceBroken, on by default within Enhanced Mode). In the same hand, drawn again if it was drawn, the other hand stays as it is:
  1. another copy of the same weapon;
  2. the best of the same type (a sword for a sword, a mace for a mace; damage as your inventory shows it);
  3. the best with as many hands (sword, dagger, axe, mace; or greatsword, battleaxe, warhammer);
  4. the best melee weapon that fits. A shield: your best other shield.
  - A bow or crossbow: the best other bow or crossbow you have ammunition for. None left: a notice, its set is forgotten, and your next tap of R brings your most recent other set and draws it, in and out of combat. A bow you equip later is a set again.
  - The new weapon takes the place of the broken one in your sets. A repaired weapon that comes back is not swapped in by itself.
  - Not after a disarm (R fetches that weapon), not for what you sell, store or drop, and not when a script takes other gear at the same moment (jail, quests).
- By type: a kind you have not used yet, or no longer carry, is skipped. When there is nothing to switch to, a notice says so. The last bow set or spell set is never pushed out by five swords.
- A weapon with a spell in the other hand counts as melee, a staff as magic.
- The weapon of the last set is gone: the set before it of the same kind, then the best weapon of the same type.
- **Knocked out of your hand?** The mod follows that very weapon and R brings it back from any distance, also when it fell through the floor, as long as the game still keeps it. Weapons you drop, sell or store yourself stay where you put them, and so do stolen ones.
- 1.5 seconds after a switch the mod looks at your hands: if the weapon is not there, it tries once more, then a notice tells you. `Rearm.log` has a line for every press of the key, with the reason when Enhanced Mode does not use it.
- Each switch waits a quarter of a second for a second tap (adjustable).
- While a bow is being drawn, R lowers it, as in the normal game.

**Followers get a disarmed weapon back** is a separate checkbox (bFollowerWeapons, off by default): about 3 seconds after a follower is disarmed the weapon is back in the hand.

Not included: throwing weapons of other mods, unless they are made as bows or crossbows.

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
| bEnhancedMode | 0 | 1 = Enhanced Mode (above) |
| iSwitchMode | 0 | Enhanced Mode, what a tap switches through: 0 = by type (melee, ranged, magic), 1 = your last 5 sets, one after another |
| bSwitchOutsideCombat | 0 | Enhanced Mode: 1 = a tap switches outside combat too |
| bReplaceBroken | 1 | Enhanced Mode: 1 = a weapon or shield that breaks in your hand is replaced at once |
| fSheatheSeconds | 1.0 | Enhanced Mode: how long to hold the key to put the weapons away |
| fDoubleTapSeconds | 0.25 | Enhanced Mode: how long a tap waits for a second one |
| sRemoveKey | Delete | Enhanced Mode: hold this key and tap the key to take the set in your hands off the list. Names as for sHotkey; empty = off |
| bFollowerWeapons | 0 | 1 = followers get a disarmed weapon back |

All of them except sHotkey and sRemoveKey can be changed in game: F1 > Quick Draw Rearm > Settings.

By default the key is the game's own Ready Weapon key, so a remapped key works too.

## Requirements

- SKSE64
- Address Library for SKSE Plugins
- Optional: SKSE Menu Framework (the settings page in game; without it, use Rearm.ini)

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
2. Add `dist/QuickDrawRearm-<N>.zip` (SKSE/Plugins/Rearm.dll, SKSE/Plugins/Rearm.ini, Rearm_GPL-3.0.txt, THIRD-PARTY-NOTICES.txt) and `dist/QuickDrawRearm-<N>-changelog.txt`.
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
