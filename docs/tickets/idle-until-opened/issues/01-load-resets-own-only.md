# A load takes back only what the mod changed

Type: task
Status: ready-for-agent

At every load, `areas/player/PlayerActions.cpp` `onSessionLoaded` turns off god mode and immortality and turns collision back on, "whoever set them", and `areas/world/WorldActions.cpp` `onSessionLoaded` sets the game speed back to 1 where it is not. With the panel never opened, a load undoes the console's `tgm`, `tim` and `tcl`, which the game keeps across a load, and the speed another mod or the console set. That is the mod changing the game without being used.

## Fix

- The player's switches keep whether the mod turned each on (god mode, immortality, no clip), set by the switch's turn on and cleared by its turn off. `onSessionLoaded` turns off in the game only what the mod had on. The session tracker's `clear` runs before the modules' `onSessionLoaded` and forgets what was on, so the flag is the player module's own.
- The game speed action keeps whether the mod set the speed; `onSessionLoaded` puts it back only then. A load still ends the mod's speed ([ADR 0002](../../../adr/0002-operation-classes.md): a temporary value goes back to the game's own).
- A checkpoint the panel loads works as now: the switches are turned on again after the load (`turnBackOn`).
- `HitReadout`'s `onHitReadoutSessionLoaded` turns the readout off only while it is on, so a load does not log "Debug views: damage off" for a readout that was never on.

## Check

Through devbench, panel closed: `tgm` in the console, load a save, `player` still has god mode, as without the mod. Then `run player.godMode on`, load a save: it is off. The same with `sgtm 0.5` and `run world.gameSpeed`.
