# Console commands

Status: needs-triage

Developer » Console: the game's commands, listed and offered as they are typed.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Commands | The game's console and script commands from its own table: name, short name, parameters and their help; a press puts the command on the command line | FT |
| Completion | The first letters of a command typed, the commands that start so are offered; after a command, a form for a parameter, by name or editor ID | FT |

## Notes

- **Why:** in VR every letter is typed on the VR keyboard. A command half remembered is found in the list, and its parameters seen before it runs. The game's `help` lists the commands in the console, but on VR with Baka Framework, whose `help` replaces the game's, it crashes the game; the list here reads the table and runs nothing.
- **What exists:** Developer » Console: the output, the command line with Earlier and Later, the shortcuts from `ConsoleShortcuts.toml`, the selected reference.
- **How:** `SCRIPT_FUNCTION::GetConsoleFunctions()` (VR's count, 0x203, in FO4-CommonLib) and `GetScriptFunctions()` (819), each with its name, short name, help text and parameters' names and types. Fusion Tools builds its completion from the same two tables, the reference functions first after `target.`.
- **Shared:** the condition functions are the same table's script functions; [conditions](../conditions/spec.md) names its lines from it.
- **Cost:** the list, small; completion, medium: where the offers show while the VR keyboard is up, and the forms by name.

## Open questions

- `GetScriptFunctions()`: its ID and its count of 819 on VR, which FO4-CommonLib does not tag; checked in the game with devbench before the list is shown.
- Completion's place: a row of offers above the command line, pressed with the ray, while the VR keyboard is open?
- A form by name: the runtime keeps few editor IDs, so the forms offered are those with a name, or the plugins' editor IDs read from the files as Fusion Tools does ([cells](../cells/spec.md) asks the same)?
