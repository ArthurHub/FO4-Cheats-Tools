# World toggles

Status: ready-for-agent

World » Toggles: what the console's world switches do, with their state shown, and clearing the area.

## Done when

AI, combat AI, detection and grass are switched off and on, each showing its state as the game has it; the actors near the player are killed, pacified or resurrected, after a question.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| World » Toggles | AI, combat AI, detection, grass and the like, with their state shown | New |
| Clear the area | Kill, pacify or resurrect every actor near the player, after a question | New |

## Notes

- No target is needed: the area is what is near the player (the framework's `game::findReferencesNear`, `core/game/Places.h`).
- **Clear the area** is destructive, so it asks first. The player's companion and essential actors are left out, and the question counts who is in it.

## To verify first

- Where the game keeps each toggle's state, so a row shows it when the console changed it. One whose state cannot be read is left out. FO4-CommonLib has combat AI's (`GetCombatAIEnabled`) and detection's (`ProcessLists::runDetection`), and none for grass.
