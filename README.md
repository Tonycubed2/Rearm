# Rearm

An SKSE plugin for Skyrim Special Edition / Anniversary Edition: **hold the Ready Weapon key (R) for 4 seconds to get your weapons back** after a disarm, a knockdown or anything else that took them out of your hands. No menus.

## What it does

- **Remembers your loadout.** Every time you equip a weapon, a shield, ammo or a spell in a hand, Rearm remembers it. The loadout is kept in your save (SKSE co-save).
- **Hold R for 4 seconds** and the remembered loadout is equipped again and drawn. A normal tap of R still draws and sheathes as always.
- **Picks up a disarmed weapon** lying on the ground near you (within about 25 m; your own or unowned items only, never someone else's).
- **Finds a replacement** when an item is gone (sold, dropped far away, broken by a mod): the most powerful item of the same kind you carry. A weapon of the same type (sword, greatsword, bow, ...) with the highest damage, your best shield, the strongest arrows or bolts. Spells you still know are equipped again.
- **Picks the right copy** of an item when you carry several: the one with the same enchantment and tempering.
- A short notice tells you what was equipped, what was replaced and what could not be found.

## Settings

`Data\SKSE\Plugins\Rearm.ini`:

| Setting | Default | Meaning |
|---|---|---|
| fHoldSeconds | 4.0 | seconds to hold the Ready Weapon key |
| fPickUpRange | 1750 | how close a dropped weapon must be to be picked up (game units, 1750 = about 25 m; 0 = never) |
| bNotify | 1 | show what was equipped |
| bDrawAfter | 1 | draw the weapons after rearming |

The key is the game's own Ready Weapon key, so a remapped key works too.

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

## Author

tonycubed2

<!-- gpl-notice -->
## License and copyright

Copyright (C) 2026 tonycubed2

Rearm is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

It is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details: `LICENSE` in this repository, or https://www.gnu.org/licenses/gpl-3.0.html.

It is built with CommonLibSSE NG, which is licensed under GPL-3.0-or-later WITH the Modding Exception AND the GPL-3.0 Linking Exception (with Corresponding Source), so the plugin is distributed under GPL-3.0. Its complete source code is this repository: https://github.com/Tonycubed2/Rearm
