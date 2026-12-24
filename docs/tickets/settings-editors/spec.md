# Globals and settings editors

Status: ready-for-agent

## Done when

A global and a game setting are found by name, changed and put back to their value at start; a game setting changed is put back at a load; an INI setting shows the value the game runs with.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Globals | Search by editor ID or plugin; filters for switches (0 or 1) and non-zero values; steps of 1 and 10; put one back to its value at start | F4S, FT |
| Game settings | Search and edit live; put one back to its value at start | New, FT |
| INI settings | Search and read; not edited | New |

## Notes

- **Why:** in the game these are console commands (`set`, `setgs`, `setini`) that need the exact name, typed on the VR keyboard; F4Settings, which the globals' page follows, is flat only, as is Fusion Tools, whose Globals / Settings page edits the globals and the game settings by their type and puts one back to the value it first saw in the session. Globals are what quests gate on and where mods keep their toggles and counters (Survival's rules and the legendary chances are globals), so finding one, seeing the switches among them and putting one back is a debugging tool.
- **What exists:** the framework's `game::findSetting` finds a game or INI setting by name, its `game::heldSettings()` puts back what the mod changed, the areas read and write globals already, and `FilteredList` / `SectionedList` carry long searchable lists. The work is the views over them.
- **Classes:** a game setting is not saved by the game, so it is held and put back at a load, as jump height is; a global is saved, so its change is persistent, its undo the value at start ([operation classes](../../adr/0002-operation-classes.md)).
- **Cost:** medium: each list is thousands of entries (the game settings, the INI settings, the load order's globals), and the search is the feature.

## Decided

- **INI settings are read-only.** Nothing in a setting says whether a change is seen live or was read once at startup, and the game writes a changed preference to `Fallout4Prefs.ini`, so an edit could outlive the session. Editing the ones that are no preference, through the game's own handler (`SettingHandlerMap::SettingUpdated`), can come later.
- **Held kinds:** the framework's `game::heldSettings()` holds a float and a bool; a whole number, an unsigned one and a string need a framework commit.
