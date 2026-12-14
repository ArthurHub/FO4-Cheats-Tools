# Leveled lists

Status: needs-triage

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
- **How:** a list's entries and its script-added entries are `TESLeveledList`'s (`scriptAddedLists`, `scriptListCount`). A roll through `TESLeveledList::CalculateCurrentFormList`, or by adding the list itself, which the game resolves, as the console's `additem` does with a list's form ID.
- **Classes:** Roll adds items: persistent. Spawn places actors in the spawn registry, as Actors » Spawn does.
- **Cost:** medium: a new list of the load order's records, and a page for one list's entries.

## Open questions

- Roll: add the list and let the game roll, or calculate and add each? The calculation also gives a count without adding: worth a "100 rolls, counted" line, for a mod's entry that should come out one time in ten?
- `TESLeveledList::CalculateCurrentFormList` has no VR tag in FO4-CommonLib: checked in the game before use.
- An entry that is a list itself: opened in place, or a link to its own page?
- The NPC lists: a page of their own under Actors, or a type in Spawn?
