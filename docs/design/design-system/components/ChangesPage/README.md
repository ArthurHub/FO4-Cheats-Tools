Developer » What changed: a mark set now, and later the list of what differs from it, to see what a quest stage, a terminal or a mod just did.

- **Mark**, an action row that stays at the top: keeps the state in memory, muted when ("at 13:45", "at 13:45, before a load"). It watches for three seconds first and is pending meanwhile, so what changes by itself is known before the player does anything. A second mark replaces the first; a load leaves it, so two saves can be compared.
- **Compare**, under it, off until there is a mark: lists what differs now. The list is read again by its press alone.
- **The changes**, scrolling, in sections that fold (`SectionHeader`) with their counts, those with none left out: You (level, actor values, perks, spells given, factions and how each treats you), Items you carry, Quests (status and stage, the stages done, the objectives), Globals, Game settings; then **Changes by itself**, folded at first: the clock, health and action points, and the globals and values that changed while the mark watched.
- **A row**, read-only: its name, by editor ID where its own page has it so, and "before » now" at the right. The help line has what kind of thing it is, its form ID and plugin.
- With none it says to press Mark, to press Compare, that nothing changed, or that the search finds none.
- **Search**: by a change's name and by what it was and is.
- Nothing in the game changes: no amber, no star. Snapshot (`CheckpointsPage`) writes the changes in its file while there is a mark.
