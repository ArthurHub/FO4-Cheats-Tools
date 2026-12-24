# Every cell

Status: ready-for-agent

## Done when

An interior of a mod is found by its name or editor ID and Go moves the player in; an exterior cell is reached by its worldspace, X and Y, and a named one from the list.

Navigation » Cells: every cell of the load order, interior and exterior, to go to.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Interiors | Every interior cell of the load order, by plugin, searchable by name and editor ID; Go moves the player in, as the console's `coc` | FT |
| Exteriors | A worldspace chosen, an X and a Y, and Go, as the console's `cow`; a worldspace alone goes to its center | FT |
| Named exterior cells | The exterior cells with a full name, listed by it | New |

## Notes

- **Why:** Test cells lists 18 cells, Map markers the places the map marks, Bookmarks the places kept. A mod's new interior (a player home, a dungeon) is reached with `coc` and its editor ID, which the player has to know and type on the VR keyboard. An interior with no map marker outside it, or an exterior spot a mod changed, has no other way in.
- **What exists:** Test cells' Go moves the player into a cell by its form (`NavigationActions.cpp`), Bookmarks keep a place by plugin and local form ID, `SectionedList` carries the list by plugin with the search.
- **Where they come from:** the interiors from `TESDataHandler::interiorCells`. Most exterior cells are not loaded and not in their worldspace's map; Fusion Tools finds them from each plugin's offset data of the worldspace (`TESWorldSpace::offsetDataMap`, a grid square where the plugin has a cell).
- **Editor IDs:** the game keeps a cell's at run time on VR, in its editor-ID map (`TESForm::GetAllFormsByEditorID`), which the console's form offers read: 1,423 cells in a long load order, QASmoke among them. A few of the map's entries point to no form: each is checked against the form-by-ID map before it is read (`GameFormOffers.cpp`).
- **Cost:** medium: thousands of interiors with a long load order, and a list from the load order with the search as its feature, as the other browsers.

## Decided

- **Interiors first**, a list by plugin. Go is Test cells' own, `PlayerCharacter::CenterOnCell` with the cell's form, which needs no editor ID: the COC marker, else the cell's center.
- **Exteriors are no list of grid squares**, thousands of rows with no name: a worldspace and two value rows, X and Y, with the named cells listed beside.

## To verify first

- Where `CenterOnCell` lands in an interior with no COC marker: the 18 test cells all have one.
- Exteriors: `TESDataHandler::GetCellFromCellCoord` with `CenterOnCell` in place of the console's `cow`; and where it lands (in water, under a rock).
