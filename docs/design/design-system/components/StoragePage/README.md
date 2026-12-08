Items » Storage (milestone 14b): eight containers that open from the panel, kept where nothing of the mod's own is in the save.

- **The containers** already exist in a vanilla cell the player never visits, known by their form IDs; which ones, and how one opens from the panel while its cell is not loaded, is checked when the milestone starts.
- **Eight rows**, with no section heading (the page is one list), Weapons, Armor, Ammo, Aid, Misc, General 1, General 2, General 3 (labels only: any of them holds anything), each with **Empty** before **Open**, as Bookmarks' Remove before Go.
- **Open** shows the container beside the inventory, as a container in the world does. The panel minimizes while it is open, and comes back on this page when it closes. Persistent; the star keeps Open, never Empty.
- **Empty** is destructive: outlined in `red`, asking first (`ConfirmDialog`): "Empty Weapons? This deletes the 37 items in it. Reset does not bring them back." The result names what went: "Emptied Weapons: 37 items deleted." Not the last action.
- **The help line** says what Open does, how many items are in it, then where the container is: "Weapons: Opens it beside your inventory; the panel minimizes. 37 items in it. A vanilla container in a cell you never visit, so nothing of the mod's own is in the save. It stays in the save."
- Not carried: Cheat Terminal's scratch containers (copy and purge) and its quest-item tricks.
