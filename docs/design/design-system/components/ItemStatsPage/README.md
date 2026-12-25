Items » Stats, after Mods: the numbers of one weapon or armor you have, as its mods made them, changed in the game at once. For trying a weapon or armor mod's numbers without the console or xEdit: set a value, fire, see it.

- **At the top**, scrolling with the list, under the folding heading that names the item and where it is ("Hardened Combat Rifle · held"): **Item**, the choice `ModsPage` has: what you hold, at first, what you wear, then what you carry. Here it has every weapon and armor, not only those a mod fits.
- **Sections**, folding, each with its count, by what the item is:
  - a weapon: **Damage** (its own, each type beside it, criticals), **Attack** (speed, reload speed, magazine, projectiles, action points, a melee weapon's reach; then its ammo and what it fires, read only), **Aim and range** (a gun's spread, recoil and ranges);
  - an armor: **Resistances** (its rating, and each damage type's);
  - both: **The item** (weight, value; its mods, read only).
- **Rows** are `ValueRow`s, as `GlobalsPage`'s: the slider over a range made for the value, and the value box, which types past it.
- **A changed value is amber**, with the dot and the value from before in a tag, "Was 33", and Reset in the slot. The mod holds it, unlike a global: a save has the item as it was, and Reset or a load puts it back.
- **Read only**: a gun's spread and recoil while it is not in hand, as the game works them out for the weapon in hand alone. The help line says so.
- **The help line** says what the stat does and its unit, a gun's shots a second at its speed, and the value from before: "(It was 33)". An item with no mods and no data of its own takes its numbers from its record: the help line says that every copy changes.
- **On now** on the front page has one line for every changed stat: "Changed stats: Hardened Combat Rifle", or how many items. Its Turn off puts all back.
- **Search**: by a stat's name, in the item shown.
- **Empty** (`EmptyStates`): with no weapon or armor, one muted line.
