# Load-order browsers

Status: needs-triage

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Form browser | Every record by type, plugin and form ID; by editor ID too, for the types the game keeps | New, EE |
| Who changes it, what points to it | The plugins that change a reference; the records that point to a base record (a weapon's ammo, the recipes that make or use it): a reverse index of the load order | New, EE |
| Cell browser | Every interior, and exteriors by worldspace and grid; Cheat Terminal has only its debug cells | New |

## Notes

- Editor IDs: Fallout 4 VR keeps an editor ID map (VR `0x59357F0`; 211,531 entries in the test load order). Checked in the game, by editor ID through the console: weapons, armor, aid, misc items, ammo, quests, perks, actor values, factions, races, keywords, weathers, globals and cells are found; NPCs are not (`WorkshopNPCMale` and `CompanionPiper` are in `Fallout4.esm` and are "not found"). So the mod finds by editor ID only those kinds, and shows an NPC by its name, form ID and plugin. The test load order has BakaFramework, which may fill part of the map: run without it before relying on a kind that is not vanilla's own.
