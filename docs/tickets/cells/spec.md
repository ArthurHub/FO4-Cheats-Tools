# Every cell

Status: needs-triage

Navigation » Cells: every cell of the load order, interior and exterior, to go to.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Interiors | Every interior cell of the load order, by plugin, searchable by name and editor ID; Go moves the player in, as the console's `coc` | FT |
| Exteriors | A worldspace's cells by their grid X and Y; Go moves the player there, as the console's `cow`; a worldspace alone goes to its center | FT |

## Notes

- **Why:** Test cells lists 18 cells, Map markers the places the map marks, Bookmarks the places kept. A mod's new interior (a player home, a dungeon) is reached with `coc` and its editor ID, which the player has to know and type on the VR keyboard. An interior with no map marker outside it, or an exterior spot a mod changed, has no other way in.
- **What exists:** Test cells' Go moves the player into a cell by its form (`NavigationActions.cpp`), Bookmarks keep a place by plugin and local form ID, `SectionedList` carries the list by plugin with the search.
- **Where they come from:** the interiors from `TESDataHandler::interiorCells`. Most exterior cells are not loaded and not in their worldspace's map; Fusion Tools finds them from each plugin's offset data of the worldspace (`TESWorldSpace::offsetDataMap`, a grid square where the plugin has a cell).
- **Editor IDs:** the game keeps a cell's at run time on VR, in its editor-ID map (`TESForm::GetAllFormsByEditorID`), which the console's form offers read: 1,423 cells in a long load order, QASmoke among them. A few of the map's entries point to no form: each is checked against the form-by-ID map before it is read (`GameFormOffers.cpp`).
- **Cost:** medium: thousands of interiors with a long load order, and a list from the load order with the search as its feature, as the other browsers.

## Open questions

- Where Go lands in an interior with no COC marker, and in an exterior cell (in water, under a rock): checked in the game.
- Exteriors: a list of grid squares, most with no name, or a worldspace and two values, X and Y, with Go? A named exterior cell (one with a full name) listed by it.
