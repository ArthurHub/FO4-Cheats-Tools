The modal that asks before a destructive action, saying what cannot be undone.

- Mods Config's dialog on `popup` over the `scrim`, outlined in `red`. The title asks the question with the verb and the thing: "Delete Combat Rifle?"
- The text says what happens and what cannot be put back: "Reset does not bring it back."
- Two buttons: Cancel (quiet) and the verb (solid `red`, `on-red` text). Never "OK" or "Yes". The dialog makes no save of its own: the way back from what Reset does not undo is a checkpoint made beforehand (`CheckpointsPage`).
- Used for the destructive class: deleting a reference, setting a quest stage, killing every actor near the player. Removing every item and loading a checkpoint are destructive too but do not ask: their red rows run them at once (`BulkAddsPage`, `CheckpointsPage`).
