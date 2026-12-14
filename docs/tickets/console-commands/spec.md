# Console commands

Status: ready-for-agent

Developer » Console's command line and output, as Fusion Tools' console has them, drawn for VR: the commands offered as they are typed, with their usage, a form offered for a parameter, the game's error lines in red, a command kept as a shortcut. The game's own console is left as it is.

## Done when

Typing a command's first letters offers it, with its parameters and help, while the keyboard stays open; a form is offered for a command's parameter; the game's error lines are red; a command that ran is kept as a shortcut; the panel's search finds a command. Each is checked through devbench, then in the headset.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Commands | The game's console and script commands, from its own table: name, short name, parameters with their names and types, help, and whether it acts on a reference | FT |
| Offers | In the output's place while the command line is edited: the line empty, the 10 most recent commands, then every command from A to Z; text typed, the commands that match; nothing matches, the output again. A row each: name, short name, parameters. The list scrolls with the thumbstick, as the other lists | FT |
| Matching | A name or short name that starts with the text first (`tgm` and `ToggleGodMode` both), then the names that hold it, then the commands whose help holds it (`god` finds tgm, `weather` finds fw) | FT, New |
| Usage line | Pinned at the offers' top: the command on the line, or the offer under the ray: name, short name, parameters with their types, the game's help. A name the table lacks is marked unknown there; Run still runs it | FT |
| Taking an offer | A press puts the offer's full name and a space in place of the word being typed; the line stays edited, so the keyboard stays open. After `player.` a reference function keeps the `player.`; after any reference and its point, the reference functions come first among equal matches, as the game flags few (SetPos, not AddItem) | FT |
| Forms for a parameter | After a command, once three letters of a parameter are typed, the forms it takes: a row each with the name, the editor ID where the game keeps one, and the plugin. A press puts in the form ID in hex, or after `coc` and `cow` the cell's editor ID | FT |
| Error lines | The game's lines that hold "error", "unknown command", "not found" or "invalid", or the phrases Fallout 4 VR prints for a command that does not compile ("missing parameter", "required for parameter", "compiled script not saved", "does not contain"), in red under the command that printed them; the command's echo and restatement (`Command: tgm`) never | FT, New |
| Keep as shortcut | **Keep**, a bookmark icon on the command line between Later and Run: the line, or on an empty line the last command run, kept as a `[[shortcut]]` of `ConsoleShortcuts.toml`, named by its text, running that one command. Disabled while there is neither | New |
| Keys | On flat, and on a physical keyboard in VR: Tab takes the selected offer, the first while none is selected; Ctrl+Up and Ctrl+Down select among the offers, the selection drawn focused; Up and Down step the history as Earlier and Later do | FT |
| The line being typed | Later, or Down, past the newest command gives back the line that was being typed before Earlier, or Up, left it | FT |
| Commands in the search | The panel's search finds the game's commands by name, short name and help; a press opens Developer » Console with the command on the line | New |

## Notes

- **Why:** in VR every letter is typed on the VR keyboard. A command half remembered is found as its first letters are typed, or by a word of its help, and its parameters are seen before it runs. The game's `help` lists the commands in the console, but on VR with BakaFramework, whose `help` replaces the game's, it crashes the game; the offers read the table and run nothing. The empty line's list is the list of the game's commands: no page of its own.
- **What exists:** Developer » Console ([ConsolePage](../../design/design-system/components/ConsolePage/README.md)): the output, its echo in green and the game's lines muted, the mod's own refusals in red; the shortcuts from `ConsoleShortcuts.toml`; the command line with the selected reference, Earlier, Later and Run.
- **Where the offers go:** the framework's VR keyboard opens under the panel, its top over the panel's bottom edge by 14% of the panel's width (about 190 px of the default panel's 864 px height), so while typing it covers the help line and the command line; its own top row shows the field's text ([vr-keyboard.md](../../../external/FO4-CommonFramework/docs/tech/vr-keyboard.md)). The offers and the usage line take the output's place, above the keyboard. Flat has the same layout, though nothing covers its help line there.
- **The keyboard stays open:** a press beside the field leaves it, which ends the edit and closes the keyboard. A press on an offer keeps the field edited, so the next word is typed at once.
- **The table:** `SCRIPT_FUNCTION::GetConsoleFunctions()` (VR's count, 0x203, in FO4-CommonLib) and `GetScriptFunctions()` (819), each entry with its name, short name, help, parameters' names and types, and whether it is a reference function. Read once, at first need. A plugin adds its commands to the same table, so they are offered as the game's. Fusion Tools builds its completion from the same two tables, without the duplicates.
- **Which forms:** those of the parameter's type in the table: items for `additem`, actor bases for `placeatme`, and so on. An actor value parameter offers the actor values' names, an axis X, Y and Z, a reference `player` and the console's selected reference.
- **Where the forms come from:** the game's editor-ID map (`TESForm::GetAllFormsByEditorID`, CommonLibF4's `TESForms.h`; VR address library 0x1459357F0, its lock 0x145936258, status 2), and the forms' full names, read at first need. A check in VR counted 211,531 entries and found items, quests, perks, actor values, factions, races, keywords, weathers, globals and cells by editor ID, and no NPC: an NPC is offered by its name. No plugin file is read from disk; [cells](../cells/spec.md) may read them for the cells' editor IDs.
- **Keep:** the shortcut is appended to `ConsoleShortcuts.toml` with the file's comments and layout kept, named by the command's text; a better name is set in the file. Run empties the line, so on an empty line Keep keeps the last command run, and its help line names the command it keeps. Where a shortcut runs exactly that command already, the help line says so and nothing is added.
- **The recent commands** are the history's newest 10; the history keeps 100, which Earlier and Later step through.
- **Not here:** picking an invisible or precombined thing with a press is [pointing](../pointing/spec.md)'s; the selection's highlight in the world is [target](../target/spec.md)'s Outline, and the pick as the console's selection its Console selection; the selected reference's details are [inspect](../inspect/spec.md)'s.
- **Not carried:** BetterConsole's info tree; Fusion Tools' batches of pasted commands and its output filter ([ADR 0004](../../adr/0004-reference-mods-not-targets.md)).
- **Shared:** the condition functions are the same table's script functions; [conditions](../conditions/spec.md) names its lines from it.
- **Cost:** the table and its matching, small; the offers on the keyboard's edit, the usage line and the keys, medium; the forms by name, medium.

## Open questions

- `GetScriptFunctions()`: its ID and its count of 819 on VR, which FO4-CommonLib does not tag. `GetConsoleFunctions()` has no VR tag either. Both are checked in the game with devbench, and tagged, before the table is read.
- The editor-ID map: the check that found its kinds had BakaFramework loaded, which may fill part of the map; a kind is checked without it before the offers rely on it. Its IDs (642758, 910917) have no VR row in the older `addrlib.csv` some players run: how the read keeps an older address library from failing the load is decided as it is built.
