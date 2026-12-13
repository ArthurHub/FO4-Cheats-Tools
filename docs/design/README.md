# Cheats and Tools FO4 VR design

A toolkit for changing and testing the running game in Fallout 4 VR and flat Fallout 4, without leaving the game or typing console commands. One panel, in the world operated with a controller ray in VR, a window on the screen operated with the mouse on flat, for three purposes:

- **Cheating**: get past the game's limits, get equipment, change the character.
- **Experimenting**: build encounters, change NPCs and the world, try the game's mechanics.
- **Testing mods**: set up a test quickly, read the game's state, repeat the test, clean up after it.

It grows in steps, each a reason to use it:

1. **Cheat Terminal for VR** (phase 1, built): cheats, equipment, spawning, teleporting, the game's settings. It brings players.
2. **A sandbox** (phases 2, built, and 3): checkpoints, debug views, then a thing in the world picked, inspected and changed. It makes the mod interesting on its own.
3. **A developer toolkit** (the backlog): inspectors, load-order browsers, settings editors, other mods' test tools. It makes the mod infrastructure for Fallout 4 VR modding.

What sets it apart from another cheat menu: pointing at the world, tracked changes that clean up, tests repeated from a named save, and other mods plugging in.

## Documents

- [Tickets](../tickets/README.md): the work still to build, and how it is done.
- [ADRs](../adr/): the decisions every feature is built on.
- [Design system](design-system/README.md): the panel's look, shared with Mods Config FO4 VR's.

## Design principles

| Principle | Meaning |
| --- | --- |
| Fallout 4 VR first, flat too | One source builds a DLL for each game. VR leads the design; flat gets each feature its game allows |
| VR-native | Everything works in the headset. Point at a thing to act on it, where Cheat Terminal acts on "the nearest". On flat, the mouse and the crosshair take its place |
| Immediate | A change takes effect as it is made, while the game keeps running |
| From the load order | Items, perks, weather, map markers, factions, NPCs, quests come from the game data, so DLC and mods show without patches. A curated list ships as data the player can extend, only where the data lacks it |
| No console knowledge needed | Common operations need no command, form ID or engine term |
| One control per value | A value is one control that shows the current value, not lists of "Set to" and "Current value" entries |
| Repeatable | A test is set up once and kept as a named save; loading it starts the test again |
| Visible | Every action says what it did. What the mod has on or changed is listed on the front page, where the panel opens |
| Tracked and reversible | The mod writes nothing of its own to the save, tracks what it spawned and changed in the session, and Reset puts it back ([ADR 0002](../adr/0002-operation-classes.md)) |
| One action model | Every operation is a registered action that every way in runs ([ADR 0001](../adr/0001-one-action-model.md)) |
| DLL only | No plugin, and no cheat is a perk ([ADR 0003](../adr/0003-cheats-without-a-plugin.md)) |
| Extensible | Other mods add their own test tools |

## Mods Config FO4 VR

The two mods share the panel's interaction and look, and stay apart in purpose. This mod's settings are edited in Mods Config, not in a menu of its own.

The panel opens only from Mods Config: its quick launch entry, or the Open button on the mod's page, closes Mods Config and opens the panel. Without Mods Config FO4 VR the panel cannot be opened in VR. On flat two keys of the config open it too: an open key that opens and closes it (none at first), and a minimize key (Shift+Insert at first). As in Mods Config, the panel is either open or minimized, never pinned in the world while the player plays.

| Mods Config FO4 VR | Cheats and Tools FO4 VR |
| --- | --- |
| How mods behave | The running game |
| Saved preferences | Actions and temporary overrides |
| Config values | Game state and diagnostics |
| Normal play | Experimenting and testing |
| Each mod's own settings | General game and developer operations |

## Not goals

- A replacement for the Creation Kit, xEdit, a debugger or a save editor.
- Load-order conflict scanning (previs, record overrides, leveled lists): xEdit and In-Game Dev Tools do it. Inspecting a reference names the plugins that change it, which is the part a test needs.
- A gameplay overhaul, a settlement building framework, or a scripting language.
- A patcher: an edit to a base record lasts until the game quits.
- Cheat Terminal's one-script-per-action features ([ADR 0004](../adr/0004-reference-mods-not-targets.md)).

## Names

| What | VR | Flat |
| --- | --- | --- |
| Player-facing title | **Cheats and Tools FO4 VR** | **Cheats and Tools FO4** |
| Short name, Mods Config's quick launch entry | **Cheats & Tools** | **Cheats & Tools** |
| The title bar's first crumb | **CHEATS & TOOLS** | **CHEATS & TOOLS** |
| DLL, F4SE plugin, devbench tool, the Data folders | `CheatsToolsFO4VR` | `CheatsToolsFO4` |
| Config, under `My Games\Fallout4VR` or `My Games\Fallout4` | `Mods_Config\CheatsToolsFO4VR\CheatsToolsFO4VR.toml` | `Mods_Config\CheatsToolsFO4\CheatsToolsFO4.toml` |

The repository is `FO4-Cheats-Tools`, the mod class and its source `CheatsToolsFO4`, the C++ namespace `cheats_tools`.
