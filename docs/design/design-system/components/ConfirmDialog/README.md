The modal that asks before a destructive action, saying what cannot be undone.

- Mods Config's dialog on `popup` over the `scrim`, outlined in `red`. The title asks the question with the verb and the thing: "Set stage 40 of The Molecular Level?"
- The text says what happens and what cannot be put back: "This runs the stage's scripts. What they change stays: setting another stage does not undo it, and Reset does not either."
- Two buttons: Cancel (quiet) and the verb (solid `red`, `on-red` text). Never "OK" or "Yes". The dialog makes no save of its own: the way back from what Reset does not undo is a checkpoint made beforehand (`CheckpointsPage`).
- Used for the destructive class: deleting a checkpoint (`CheckpointsPage`, milestone 10, its first use); setting a quest stage and starting, stopping, completing or resetting a quest (`QuestPage`, milestone 13); emptying a storage container (`StoragePage`, 14b); later deleting a reference and killing every actor near the player. Removing every item and loading a checkpoint are destructive too but do not ask: their red rows run them at once (`BulkAddsPage`, `CheckpointsPage`).
