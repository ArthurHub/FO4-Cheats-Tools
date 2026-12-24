# Leveled lists

Status: ready-for-agent

## Done when

A list a mod adds to by script shows its entries with the added ones marked; Roll adds what it gives; an NPC list's Spawn places what it gives, and Remove spawned takes it away.

The load order's leveled lists, as the game has them now, and what they give.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Leveled items | Every leveled item list of the load order, by plugin, searchable by editor ID; its entries now: level, count, chance none, flags, and the entries a script added marked | FT |
| Roll | Add what the list gives at the player's level, a chosen number of times, as a container or a vendor gives it | FT |
| Leveled NPCs | The same for the leveled actor lists; Spawn places what the list gives | FT |

## Notes

- **Why:** a mod puts its items and creatures in the game by adding them to the vanilla leveled lists, often by a script at its first run (`AddForm`), so two mods do not overwrite each other's list. Testing that asks: is my entry in the list now, and does it come out at this level. The console has no way to show a list's entries.
- **Not conflict scanning** ([not goals](../../design/README.md#not-goals)): the list as the game holds it in this session, the load order's last version with what scripts added, not which plugin's version won.
- **What exists:** the item index reads the leveled lists already, for what the game gives (`ItemIndex`'s rule); Actors » Spawn lists the NPCs, leveled ones among them; `FilteredList` / `SectionedList` carry a list by plugin with the search.
- **How:** a list's entries are `TESLeveledList`'s `leveledLists`, `baseListCount` of them, the script-added ones included; `scriptAddedLists` (`scriptListCount`) points to those among them, which marks them.
- **Classes:** Roll adds items: persistent. Spawn places actors in the spawn registry, as Actors » Spawn does.
- **Cost:** medium: a new list of the load order's records, and a page for one list's entries.

## Decided

- **Where:** one page under Developer, as the lists have editor IDs and no names, with Items and NPCs a choice of its filters. Not in Actors » Spawn, which lists NPC records; its spawn registry is used.
- **Roll adds the list itself**, a chosen number of times, and the game rolls it, as the console's `additem` does with a list's form ID: its mods and legendaries come out as in play. Fusion Tools does the same, at most 100 items or 20 NPCs.
- **A list in a list** opens its own page, with Back.
- **Later:** "100 rolls, counted", read-only, through `TESLeveledList::CalculateCurrentFormList`, once its VR address is checked.
