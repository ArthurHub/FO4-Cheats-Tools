# Items added to leveled lists by script

Status: ready-for-agent

The item browser's "Obtainable weapons and armor only" may leave out a mod's items that a script adds to the leveled lists. Seen in the code, not yet in the game.

## The problem

What the game gives is found by walking the leveled lists, containers, NPCs and recipes (`obtainableItems` in [ItemScan.cpp](../../../src/areas/items/ItemScan.cpp)). `addReachable` reads a list's own entries (`leveledLists`, `baseListCount`) and not those a script added (`scriptAddedLists`, `scriptListCount`). A weapon or armor a mod gives only by adding it to a list by script (`AddForm`, often at the mod's first run) is taken as unobtainable. The option is on by default, so the browser does not list it.

## Done when

With the option on, a weapon a script added to a leveled list is in the browser, in a list's entries or in a list within one; one nothing gives still is not.

## Fix

- `addReachable` walks the script-added entries as it does the list's own.

## To verify first

- **It happens:** in the game, a weapon that nothing else gives, added to a list by a mod's script, is missing with the option on and there with it off.
- **The fields on VR:** `scriptAddedLists` and `scriptListCount` hold what the script added.
- **When:** the index is read once a session, on a worker, at the first search or as its page is first shown. A script that adds its items after that is missed until the next start: say so, or read again at a load? And a script may add an entry while the worker reads the list, so the added entries are copied on the game thread if the game frees or moves them then.
