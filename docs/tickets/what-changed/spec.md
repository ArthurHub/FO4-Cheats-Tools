# What changed

Status: ready-for-agent

Developer » What changed: a mark set now, and later the list of what differs since: values, globals, perks, factions, items, quests.

## Done when

With a mark set, a quest's stage set whose script changes a global and gives an item shows the stage, the global and the item, each with its value before and now, and nothing else that the player did not do.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Mark | Keeps the state now, in memory; a second one replaces it | New |
| Changes | What differs from the mark, by kind, each with before and now, read again by a button | New |

## Notes

- **Why:** "what did this stage, this terminal or this mod just do": today it is a value looked up before and after, for each value one thinks of.
- **What it compares, of the player:** actor values, perks, spells, factions and their relations, the inventory's counts, the level. **Of the game:** the globals, the game settings, and the quests' status, stage and objectives.
- **Not the snapshot** (Developer » Checkpoints, Snapshot): that is a text for a bug report, the load order and the place, and has none of these values to compare.
- **What exists:** each kind has its reader (the globals' and settings' values, the actor values, the perks, the quests' status), so the new part is keeping their answers and comparing them, which is plain std and unit tested.
- **A mark stays over a load**, so two saves can be compared; it goes when the game quits. A form made as the game runs has another form ID after a load, so those are left out there.
- **Cost:** the reads are on the game thread, on a press alone; they are measured on the Mad God Overhaul list, and spread over frames if the press is felt.

## Decided

- **What moves by itself is folded away:** the clock's globals, health and action points, the running quests' timers would fill the list. A "Changes by itself" section, folded, has the globals and values that also change in the seconds after the mark while nothing is done.
- **The player and the game first;** the target's values later.
- **In the snapshot too:** Snapshot writes the changes as a section of its file once a mark is set.
