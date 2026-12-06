# Cheats and Tools FO4 VR

> Change and test the running game in Fallout 4 VR, without leaving the headset or typing console commands.

One panel in the world, operated with a controller ray, for three purposes:

- **Cheating:** get past the game's limits, get equipment, change the character.
- **Experimenting:** build encounters, change NPCs and the world, try the game's mechanics.
- **Testing mods:** set up a test quickly, read the game's state, repeat the test, clean up after it.

What sets it apart from another cheat menu: pointing at the world, tracked changes that clean up, tests
repeated from a named save, and other mods plugging in.

> **Status: in development.** The plugin builds and loads, and does nothing yet. The work is at milestone 1
> of the [work plan](docs/design/mod-plan.md).

Built on the [FO4 Common Framework](https://github.com/ArthurHub/F4VR-CommonFramework).

## Planned features

It grows in three steps:

1. **Cheat Terminal for VR:** cheats, equipment from the load order, spawning NPCs, teleporting, the date,
   time and weather, and the game's settings.
2. **A sandbox:** point at a thing in the world to inspect it, act on it, spawn or teleport there; change
   actors; checkpoints; debug views.
3. **A developer toolkit:** repeatable tests, inspection, debug views, other mods' test tools.

Everything it changes in a session is tracked: the front page lists it, and Reset puts it back. Items,
perks, weather, map markers, NPCs and quests come from the game data, so DLC and mods show without
patches. The full list is in [Features](docs/design/features.md), and how it compares with Cheat Terminal
in [Cheat Terminal parity](docs/design/cheat-terminal.md).

## Requirements

- [Fallout 4 VR](https://store.steampowered.com/app/611660/)
- [Fallout 4 VR Script Extender (F4SEVR)](https://f4se.silverlock.org/)
- [Mods Config FO4 VR](https://github.com/ArthurHub/F4VR-Mods-Config): the panel opens from its quick
  launch, and the mod's settings are edited there.

No game plugin: the mod is a DLL only, and takes no load-order slot.

## Installation

**With a mod manager (recommended):** install the release archive with Mod Organizer 2 or Vortex and
enable it. Launch the game through F4SEVR (`f4sevr_loader.exe`).

**Manual:** extract the archive into your `Fallout 4 VR` folder so the plugin lands at
`Data\F4SE\Plugins\CheatsToolsFO4VR.dll`, then launch through F4SEVR.

## Configuration

Settings are on the mod's page in Mods Config FO4 VR. They live in a TOML file created on first run at:

```
%USERPROFILE%\Documents\My Games\Fallout4VR\Mods_Config\CheatsToolsFO4VR\CheatsToolsFO4VR.toml
```

Edits apply **live** while the game is running, no restart needed. The log is
`Documents\My Games\Fallout4VR\F4SE\CheatsToolsFO4VR.log`; the logging and debug keys are in the framework's
[debug-config guide](https://github.com/ArthurHub/F4VR-CommonFramework/blob/main/docs/debug-config.md).

## Building from source

Needs Visual Studio 2022 or 2026 (x64), CMake 4.2+ and `VCPKG_ROOT` set to a vcpkg checkout; the
framework's [Creating a new mod](https://github.com/ArthurHub/F4VR-CommonFramework/blob/main/docs/creating-a-new-mod.md)
guide has the full toolchain.

```sh
git clone --recurse-submodules https://github.com/ArthurHub/FO4-Cheats-Tools.git
cd FO4-Cheats-Tools
cmake --preset default                  # VS 2026, the solution is build/CheatsToolsFO4VR.slnx; the vs2022 preset for VS 2022
cmake --build --preset release          # or debug
ctest --test-dir build -C Release       # the unit tests
cmake --build --preset package          # a versioned .7z in build/package/, ready for a mod manager
```

- **Copy to the game on each build:** copy `CMakeUserPresets.json.template` from
  `external/F4VR-CommonFramework/mod-template/` to `CMakeUserPresets.json`, delete its comment block, set
  `COPY_PLUGIN_BASE_PATH` to your MO2 mod folder or the game's `Data` folder, then use the `custom` presets: each
  build copies the DLL and the changed files of `data/mod/` (and the game's `data/mod-vr/`) there.
- **Profiling:** the `tracy` preset is a Release build whose perf sites are also [Tracy](https://github.com/wolfpld/tracy) zones.
- **Code style:** [pre-commit](https://pre-commit.com/) runs clang-format for C++ and Prettier for JSON.
  Run `pre-commit install` once after cloning.
- **CI:** the same checks, a Release build and the unit tests run on GitHub for each push and pull request to `main`.

## Design

The design documents are in [docs/design](docs/design/README.md): the features, the work plan, the
open questions, and the panel's design system.

## Support

- [Report a bug](https://github.com/ArthurHub/FO4-Cheats-Tools/issues)

## Credits

- Built on the [FO4 Common Framework](https://github.com/ArthurHub/F4VR-CommonFramework) by Arthur T.
- Cheat Terminal and RobCo PALM, whose features were the reference for what to carry to VR. No code or
  lists of theirs are copied.

## License

[GPL-3.0-or-later](LICENSE) WITH [Modding Exception AND GPL-3.0 Linking Exception (with Corresponding Source)](EXCEPTIONS.md).
Specifically, the Modded Code is Fallout 4 and Fallout 4 VR, and the Modding Libraries are
[F4SE and F4SEVR](https://f4se.silverlock.org/) and Windows.
