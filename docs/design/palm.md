# PALM parity

What RobCo PALM gives for cheating and testing, and how this mod handles it. Since PALM 2.0 the Spawner and the Console live in RPS UI Framework's settings menu (`src/settings_menu/` in `FO4VR-RPS_UI_Framework`), which PALM's Config and RPS UI's own holotape open. Read from PALM 2.1.0 and RPS UI Framework at `b98a5a7`. This mod's Spawner and Console sit beside RPS UI's: with both installed, the player uses either, and neither replaces the other.

PALM's wheel itself (favorite weapons, aid and grenades to the hand, gestures) is not a testing tool and is not copied, nor used to open the panel: see [Opening](#opening).

In the [Mod work plan](mod-plan.md), the Console is milestone 2; the Spawner is milestone 3, the base of the item browser. The features themselves are in [Features](features.md): the Spawner in [Items](features.md#items), the Console in [Developer tools](features.md#developer-tools). The column headings and words are those of [Cheat Terminal parity](cheat-terminal.md).

## Spawner

| Feature | PALM (RPS UI) | This mod |
| --- | --- | --- |
| Sources | Every plugin with items, in the engine's load order, plus an "All ammo" source; with Flying BRICKS loaded, All ammo lists its rounds | Changed: no All ammo source. All plugins with the Ammo type lists every round, Flying BRICKS' included if they are ammo records |
| Types | ALL, WEAPONS, ARMOR, AMMO, AID, BOOKS (books and notes), MISC, KEYS | As in PALM, as a Type dropdown beside the source, with the groups of [Items and Equipment](cheat-terminal.md#items-and-equipment) as entries under a type |
| Search | Of the sources, and of the items of the current source and type: every word must be in the name, ignoring case | Improved: the panel's one search, in the area list, finds items with everything else; the item browser shows its matches in the current source and type, and From set to All plugins searches every source |
| Adding | An item's menu: Add ×1, ×5, ×25, ammo ×1, ×25, ×100, ×1000; a weapon also offers ×100 of its ammo | Improved: any amount, on round stops or typed exactly; Add to the inventory, to a container or follower pointed at, or into the world at the pointed spot |
| Result | A line saying what was added and how many are in the inventory | As in PALM, in the help line, with a mark on the item's row until the result is read |
| Navigation | Pointer, or triggers and grips to move, open and go back | Pointer, as the rest of the panel |
| Index | Built once, of form IDs and names only; a form is looked up again when it is added, and a missing one fails safe | As in PALM |

## Console

| Feature | PALM (RPS UI) | This mod |
| --- | --- | --- |
| Output | Everything the game console prints, captured at a call site in the engine; scrolling up stops following new lines | As in PALM |
| Command line | Typed on the on-screen keyboard or on the real keyboard while the game window has focus. Enter runs, Up and Down recall earlier commands, Page Up and Page Down scroll, Escape clears | As in PALM, with Earlier and Later for history, kept across sessions; Up and Down on a physical keyboard come later. Commands run as if typed into the console, so `;` chains and commands that load or quit work |
| Status | The console's selected reference, the keyboard, window focus, and whether output is captured | As in PALM. Pointing at a thing selects it as the console's reference ([inspection](features.md#inspection-and-manipulation)) |
| Shortcut buttons | `ConsoleCommands.ini`: each `[Label]` is a button that runs its lines in order; Reload reads the file again; the defaults are God mode (`tgm`) and No clip (`tcl`) | `ConsoleShortcuts.toml` in this mod's folder under `Mods_Config`, each `[[shortcut]]` a `name` and its `commands`; each is a row of the console action, so the search finds it and Rerun runs it; Reload and the defaults as in PALM |

## Developer actions

| Feature | PALM | This mod |
| --- | --- | --- |
| A shared developer wheel | Mods register actions (a mod-qualified id, a label, a callback on the game task thread) through PALM's Developer API; shown while PALM's Developer mode is on; at most 8 actions across all mods | Replaced: mods keep using PALM's Developer wheel. This mod's [extension API](backlog.md#integrations-and-extensibility), for actions and switches without that limit, comes last, in phase 4 |

## Opening

| Feature | PALM (RPS UI) | This mod |
| --- | --- | --- |
| From the wheel | Config on PALM's wheel opens Mods Config FO4 VR; RPS UI settings (legacy) opens the Spawner and the Console | Not carried: the panel opens only from [Mods Config FO4 VR's quick launch and the mod's page](README.md#mods-config-fo4-vr) |
| Holotape | The ROCK Family Configurator holotape, given when a game starts | Not carried, as above |
