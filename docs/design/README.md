# Cheats and Tools FO4 VR design

A toolkit for changing and testing the running game in Fallout 4 VR and flat Fallout 4, without leaving the game or typing console commands. One panel, in the world operated with a controller ray in VR, a window on the screen operated with the mouse on flat, for three purposes:

- **Cheating**: get past the game's limits, get equipment, change the character.
- **Experimenting**: build encounters, change NPCs and the world, try the game's mechanics.
- **Testing mods**: set up a test quickly, read the game's state, repeat the test, clean up after it.

It grows in three steps, each a reason to use it:

1. **Cheat Terminal for VR**: cheats, equipment, spawning, teleporting, the game's settings. It brings players.
2. **A sandbox**: encounters, objects and actors moved and changed by hand. It makes the mod interesting on its own.
3. **A developer toolkit**: repeatable tests, inspection, debug views, other mods' test tools. It makes the mod infrastructure for Fallout 4 VR modding.

What sets it apart from another cheat menu: pointing at the world, tracked changes that clean up, tests repeated from a named save, and other mods plugging in.

## Documents

- [Features](features.md): every feature by capability area, with its source and milestone, and the operation classes.
- [Backlog](backlog.md): the features with no milestone yet, phase 4.
- [Mod work plan](mod-plan.md): the milestones, each with its "done when".
- [Cheat Terminal parity](cheat-terminal.md): every menu of Cheat Terminal and how this mod handles it. A reference, not a gate.
- [PALM parity](palm.md): RobCo PALM's Spawner, Console and Developer actions, which live in RPS UI Framework, and how this mod handles them.
- [Open questions](open-questions.md): decisions still open.

## Phases

A proposed order, not dates or releases; when to release is decided separately. The milestones are in the [Mod work plan](mod-plan.md), each feature's milestone in [Features](features.md).

| Phase | Goal |
| --- | --- |
| 1. Core | The action model, run from the panel and from devbench, and the Console; the item browser, the main cheats, teleporting, NPCs, time and weather; favorites, the spawn registry, Reset and Save first |
| 2. Sandbox | Mods and legendary effects, checkpoints, the entry-point cheats and debug views; then the quest browser and what is carried of the rest of Cheat Terminal |
| 3. Inspection and manipulation | A thing in the world as the target of actions: picked from a nearby list, then with the ray; acted on, inspected, spawned at and teleported to; changing actors; the debug views on the target |
| 4. Developer toolkit | The backlog, planned when phase 3 ends: the weapon and armor inspectors, the form, cell and globals browsers, moving references, game and INI settings, events, the snapshot, sharing bookmarks, the extension API |

## Design principles

| Principle | Meaning |
| --- | --- |
| Fallout 4 VR first, flat too | One source builds a DLL for each game. VR leads the design; flat gets each feature its game allows, the panel a window on the screen |
| VR-native | Everything works in the headset. Pointing, grabbing and the world are the input: point at a thing to act on it, where Cheat Terminal acts on "the nearest". On flat, the mouse and the crosshair take their place |
| Immediate | A change takes effect as it is made, while the game keeps running |
| From the load order | Items, perks, weather, map markers, factions, NPCs, quests come from the game data, so DLC and mods show without patches. A curated list of the mod's own ships as data the player can extend, only where the data lacks it (vendors, item groups such as bobbleheads, places without a map marker). Cheat Terminal's lists are not copied |
| No console knowledge needed | Common operations need no command, form ID or engine term |
| One control per value | A value is one control that shows the current value, not lists of "Set to" and "Current value" entries |
| Repeatable | A test is set up once and kept as a named save; loading it starts the test again |
| Reversible where it can be | The mod tracks what it spawned and changed in the session, and cleans up; scoped to its own changes, not a rollback of the game. The rollback is a named save |
| Visible | Every action says what it did. What the mod has on or changed is listed on the front page, where the panel opens |
| Non-intrusive | Nothing changes until the player acts, and the mod writes nothing of its own to the save. Cheats do not come back after a load unless the player asks |
| One action model | Every operation is a registered action with parameters, a class and a result. The panel, favorites, Rerun, devbench and other mods' tools all run the same action |
| Extensible | Other mods add their own test tools |
| DLL only | No plugin. A cheat is not a perk, and a feature that rests on a plugin's forms is built another way or not carried ([open](open-questions.md#dll-only)) |

## Mods Config FO4 VR

The two mods share the panel's interaction and look, and stay apart in purpose. This mod's own settings are edited in Mods Config, not in a menu of its own.

The panel is drawn on CommonFramework, as Mods Config's: vrui and ImGui, controller-ray pointing, the framework keyboard, and no dependency on ROCK. The panel's controls are the framework's. The panel shell (help line, search, area tree, the panel's host) starts in this mod, copied from Mods Config's where the framework lacks it, and moves to the framework when Mods Config moves onto it; that shell lets a mod leave out the title bar's Help (`?`), which this mod has none of. As in Mods Config, the panel is either open or minimized: it is not pinned in the world while the player plays.

The panel opens only from Mods Config: the mod registers one quick launch entry through Mods Config's native API, which the Open button on the mod's own page runs too, and pressing either closes Mods Config (`closeMenu`, which asks first about unsaved changes) and opens the panel. Without Mods Config FO4 VR the panel cannot be opened in VR: it is a requirement. On flat two keys of the config open it too: an open key that opens and closes it (none at first), and a minimize key that minimizes and restores an open panel (Shift+Insert at first). No controller binding, holotape or other way in.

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
- Cheat Terminal's one-script-per-action features (the quest fixes, the DLC's own actions, the companion fixes, custom companions): Cheat Terminal has them, and runs in VR.

Its job is finding, inspecting, changing and testing the running game.

## Names

| What | Name |
| --- | --- |
| Player-facing title | **Cheats and Tools FO4 VR** |
| Short name, Mods Config's quick launch entry | **Cheats & Tools** |
| The title bar's first crumb | **CHEATS & TOOLS** |
| Repository | `FO4-Cheats-Tools` |
| DLL, F4SE plugin, devbench tool, the Data folders | `CheatsToolsFO4VR` |
| The mod class and its source | `CheatsToolsFO4` |
| C++ namespace | `cheats_tools` |
| Config | `Mods_Config\CheatsToolsFO4VR\CheatsToolsFO4VR.toml` |

The flat Fallout 4 build follows Mods Config's pattern: **Cheats and Tools FO4**, `CheatsToolsFO4` for the DLL, the plugin, the devbench tool and the config (`Mods_Config\CheatsToolsFO4\CheatsToolsFO4.toml` under `My Games\Fallout4`), from the same source and namespace.
