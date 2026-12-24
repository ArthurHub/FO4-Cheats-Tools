# The player's actor values

Status: ready-for-agent

Player » Actor values: every actor value of the player, to read and change.

## Done when

An actor value is found by name, shows its base, permanent and current value, is changed, and is put back.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Player » Actor values | Every actor value of the player, a slider each | New, FT |

## Notes

- As Fusion Tools shows them: a slider sets the current value, the base and the permanent one in the help line.
- An actor value is saved by the game, so a change is persistent ([operation classes](../../adr/0002-operation-classes.md)); its undo is the value at start.
- The picked actor's values are [changing-actors](../changing-actors/spec.md)', with the same rows: built so that page can use them.
