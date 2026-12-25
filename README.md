# Cheats and Tools FO4 VR

> Change and test the running game in Fallout 4 VR, without leaving the headset or typing console commands.

One panel in the world, operated with a controller ray, for cheating, experimenting and testing mods. The same
source builds for flat Fallout 4 as **Cheats and Tools FO4**, the panel a window operated with the mouse.
Built on the [FO4 Common Framework](https://github.com/ArthurHub/FO4-CommonFramework).

## Features

- **Items:** every item of the load order by plugin and type with search, bulk adds, kits, weapon and armor
  mods with legendary effects, power armor ready to wear.
- **Player:** cheats (god mode, no clip, infinite ammo, one-shot kill, perfect stealth, and more), values,
  SPECIAL, perks, what is active on you and for how long, any spell or ability of the load order, faction reputation.
- **Navigation:** map markers, bookmarks kept across saves, test cells.
- **World:** date, time and timescale, weather, difficulty and damage, Survival rules, quests, workshops.
- **Actors:** spawn any NPC as an ally or a foe, companions and their cheats, vendors.
- **Target:** pick a thing near you from a list, outlined in the world in VR, and act on it: go to it, activate, enable or disable, delete; heal, damage, kill or resurrect an actor, make it essential or invulnerable; lock, unlock or change the owner of a thing. For any actor: bring it to you, make it a teammate, have it attack you or calm it, stop its AI, change its aggression, size, factions, what it carries and wears, its effects and spells, and every actor value, and play any idle animation on it. Inspect shows what the game has of it: the plugins that define and change it, where it is, its flags, lock, owner, keywords and base record, and an actor's AI package, fight, effects and perks.
- **Developer:** the console with shortcuts, checkpoints (named saves to repeat a test), the leveled
  lists with their entries as they are now, rolled or spawned from, debug views, the collision of what is near among them, the damage readout, the game's own events as they come, what changed since a mark (values, perks, items, quests,
  globals, settings), and any sound of the load order to hear.
- **Favorites** of any action, and a front page listing what is on, each with its own Turn off, and after a load
  what was on before it, to turn on again.

Lists come from the game data, so DLC and mods show without patches. What is planned next is in the
[design docs](docs/design/README.md).

## Requirements

- [Fallout 4 VR](https://store.steampowered.com/app/611660/) with [F4SEVR](https://f4se.silverlock.org/)
- [VR Address Library for F4SEVR Plugins](https://www.nexusmods.com/fallout4/mods/64879) 1.14.0 or newer
- [Mods Config FO4 VR](https://github.com/ArthurHub/FO4-Mods-Config): the panel opens from its quick launch,
  and the mod's settings are edited there.

A DLL only, with no game plugin.

## Installation

Install the release archive with Mod Organizer 2 or Vortex, or extract it into the `Fallout 4 VR` folder so
the plugin lands at `Data\F4SE\Plugins\CheatsToolsFO4VR.dll`. Launch through F4SEVR.

## Configuration

Settings are on the mod's page in Mods Config FO4 VR, kept in
`Documents\My Games\Fallout4VR\Mods_Config\CheatsToolsFO4VR\CheatsToolsFO4VR.toml` and applied live. The log
is `Documents\My Games\Fallout4VR\F4SE\CheatsToolsFO4VR.log`.

## Building from source

Needs Visual Studio 2022 or 2026 (x64), CMake 4.2+ and `VCPKG_ROOT` set to a vcpkg checkout.

```sh
git clone --recurse-submodules https://github.com/ArthurHub/FO4-Cheats-Tools.git
cmake --preset default                  # or flat, for flat Fallout 4 in build-flat/
cmake --build --preset release          # or debug / package
ctest --test-dir build -C Release       # the unit tests
```

To copy each build to the game, copy `CMakeUserPresets.json.template` from
`external/FO4-CommonFramework/mod-template/` to `CMakeUserPresets.json`, set `COPY_PLUGIN_BASE_PATH`, and use
the `custom` presets. Run `pre-commit install` once after cloning.

## Credits

- Built on the [FO4 Common Framework](https://github.com/ArthurHub/FO4-CommonFramework) by Arthur T.
- Cheat Terminal and RobCo PALM, whose features were the reference for what to carry to VR. No code or
  lists of theirs are copied.

## License

[GPL-3.0-or-later](LICENSE) WITH [Modding Exception AND GPL-3.0 Linking Exception (with Corresponding Source)](EXCEPTIONS.md).
Specifically, the Modded Code is Fallout 4 and Fallout 4 VR, and the Modding Libraries are
[F4SE and F4SEVR](https://f4se.silverlock.org/) and Windows.
