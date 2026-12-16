# Globals and settings editors

Status: needs-triage

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Globals | Search by editor ID or plugin; filters for switches (0 or 1) and non-zero values; steps of 1 and 10; put one back to its value at start | F4S, FT |
| Game settings, INI settings | Search and edit live; put one back to its value at start | New, FT |

## Notes

- **Why:** in the game these are console commands (`set`, `setgs`, `setini`) that need the exact name, typed on the VR keyboard; F4Settings, which the globals' page follows, is flat only, as is Fusion Tools, whose Globals / Settings page edits the globals and the game settings by their type and puts one back to the value it first saw in the session. Globals are what quests gate on and where mods keep their toggles and counters (Survival's rules and the legendary chances are globals), so finding one, seeing the switches among them and putting one back is a debugging tool.
- **What exists:** the framework's `game::findSetting` finds a game or INI setting by name, its `game::heldSettings()` puts back what the mod changed, the areas read and write globals already, and `FilteredList` / `SectionedList` carry long searchable lists. The work is the views over them.
- **Classes:** a game setting is not saved by the game, so it is held and put back at a load, as jump height is; a global is saved, so its change is persistent, its undo the value at start ([operation classes](../../adr/0002-operation-classes.md)).
- **Cost:** medium: each list is thousands of entries (the game settings, the INI settings, the load order's globals), and the search is the feature.

## Open questions

- INI settings: many are read once at startup, so a live change often does nothing. Read-only (the value the game runs with), or editable with a help line that says so?
