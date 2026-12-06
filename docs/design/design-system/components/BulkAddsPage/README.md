Items » Bulk adds (milestone 3): everything of a kind in one action, and Remove every item. The kits and power armor are pages of their own (`KitsPage`, `PowerArmorPage`).

- **Crafting:** every crafting component, an amount of each. **Caps and keys:** caps with an amount; every key, with DLC keys while loaded. **Magazines and bobbleheads:** every magazine; every bobblehead, which gives each its effect.
- **Ammo:** magazines of ammo for the weapon in hand, and for every weapon carried, each an amount in magazines (1, 2, 5, 10, 25, 50).
- **Amounts** use the amount control (`ActionRow`), each with its own stops: components 10 to 1000 (10, 25, 50, 100, 250, 500, 1000), caps 100 to 100000 (100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000, 100000). The stops are data. A button label too wide for its box drops to `t-detail` ("Add 10000"), as Mods Config's number display does.
- A search keeps the rows whose names it finds, and their headings.
- All persistent: the result says how many were added, with the info mark on the row until it is read. What each row covers (DLC keys while loaded, each bobblehead's effect) is in the help line.
- **Remove:** every item from the player, outlined in `red`, run at once with no question: the red button says what it is, and the help line that Reset does not bring them back and to save a checkpoint first (`CheckpointsPage`). The registry still runs it only confirmed, so devbench's run needs `confirm`.
