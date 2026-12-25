Target » Inspect: the picked reference's properties, read-only, under the target bar.

- `prop-row` lines (32 px, not pressable): the property in `green-muted` in a `prop-key-width` column, the value in `green`, with a note after it in `green-muted` (an editor ID, the kind of cell). Where the properties are names of code, as a script's variables, the column is `prop-key-wide`.
- Form IDs are written as eight hex digits; positions with a space between thousands.
- Sections: Reference, then for an actor Actor, then Base record. The reference's plugins are two lines: **Defined by**, the plugin that adds it, and **Changed by**, those that change it after, in load order.
- Each line shows only where the thing has it: Changed by, a door's, container's or terminal's Lock with its key, a thing's Owner (its own, or the place's: "by where it is"), Linked to with the keyword (ten at most, then "and 12 more"), and Follows, the enable parent. The base record's: Type, an NPC's Race, the leveled NPC it was Placed as and its Template, an item's Stats, Keywords, Model, with "missing" after it where the game has no file of it, and each Texture of its loaded 3D that is missing.
- The help line has the line's whole value, which a long list cuts, and what the property is.
- **Actor**: its AI package, whom it Fights, Teammate where it is the player's, the weapon it Holds, and each Effect on it, with its spell, and each Perk, eight at most of either, then "and 12 more". What it carries, its factions and its values are on pages of their own.
- **Scripts**, last: each script attached to the reference under a folding heading with its count of lines, folded at first: its state, its variables, then its properties, as on a quest's page (`QuestPage`), read again each half a second. With none, a muted line says no script is attached.
- Actions on the reference are action rows on the Target pages, not in the list.
