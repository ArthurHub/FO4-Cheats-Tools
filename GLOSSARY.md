# Cheats and Tools FO4

The words of the mod's design: what its cheats and tools do to the running game, and how the mod keeps its promise to write nothing of its own to the save.

## Language

**Hold**:
A change a cheat keeps on something the game saves (a global, a keyword on an actor, a weapon's data) while it is on. It is taken back before a save is written, made again after it, and ended when a save loads.
_Avoid_: Override, patch, lock

**Index**:
The load order's records of one kind (the items, the NPCs, the quests), read once in the background and kept until the game quits. The panel's lists and its search find things in it.
_Avoid_: Cache, database, catalog

**Spawn**:
What one run placed in the world in this session: NPCs, a power armor frame, settlers, a workbench or an object. The mod lists it and can remove it; after a load it is the game's own and the mod forgets it.
_Avoid_: Placement, entity
