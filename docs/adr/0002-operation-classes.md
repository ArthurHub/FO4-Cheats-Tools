# Operation classes

Each action has a class, which follows where its change lives and decides how the panel treats it: what the front page lists, what Reset undoes, what asks first. The mod writes nothing of its own to the save, so it can only promise to undo what the DLL itself holds; what the game saves is the player's, and the way back from it is a checkpoint, not Reset.

| Class | Examples | How the mod treats it |
| --- | --- | --- |
| Read-only | Inspect a reference, read actor values | Nothing changes |
| Temporary | God mode, AI frozen, a debug view, the game's speed; an override (a held weather, a frozen time of day) | Listed on the front page while on; Reset turns it off, a temporary value goes back to the game's own, and an override is released: the game chooses its own again |
| Persistent | Add items, add a perk, complete or fail a quest objective; every value (movement speed, carry weight, timescale, difficulty, the level) | Part of the save from then on; Reset does not undo it. A value is set back by hand, its default in the help line |
| Destructive | Delete a reference, set a quest stage, start, stop, complete or reset a quest, load or delete a checkpoint, remove every item | Asks for a confirmation that says what cannot be undone, but where the action runs at once from its red row. It makes no save: a checkpoint made beforehand is the way back |

## Consequences

- A cheat the DLL holds on (a flag, a hook) is temporary: a load starts without it. A value written to an actor value or a global is persistent, and the game saves it. A game setting set as a value (jump height) is not saved by the game: the mod puts back the game's value when a save loads.
- What the mod tracks (the cheats that are on, the game settings it changed, the spawn registry) lasts until a save loads or the game quits. A checkpoint loaded from the panel keeps on what was on; after any other load the front page offers to turn on again the switches it turned off.
- Extra care, and a refusal where it is unsafe: references the mod did not create, quest-critical actors, persistent references, unloaded objects, and edits to a base record, which change every copy.
