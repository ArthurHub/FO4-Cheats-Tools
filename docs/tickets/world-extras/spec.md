# World extras

Status: needs-triage

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Reset a cell | Respawn its actors and items | New |
| Game speed | Slow motion down to a freeze, while the player moves. The engine's global time multiplier, the one VATS uses (`BSTimer::SetGlobalTimeMultiplier`, VR `0x141B96320`; the console's `sgtm`). At 0 the game's time stops while frames go on | New |

## Notes

- **Reset a cell:** the cell as after its respawn timer ran out: the dead back, the containers full, the items in place, to run a combat or loot test again where it was. Checkpoints already repeat a test, whole and safer; World » Survival sets the respawn days; Remove spawned clears what the mod spawned. An interior resets as one cell; an exterior shares its state with the grid around it, and what comes back may be a quest's. The weaker of the two.
- **Game speed:** to watch a projectile, a ragdoll, an explosion or an animation slowly, or check a hit with the world stopped. It is not World » Time's Freeze, which stops the clock, not the world. The game does not save the multiplier, so it is a temporary action: back to 1 with Reset and at a load. One call and a value row once the open question is answered in the game; the address is verified first.

## Open questions

- Does the player move while the world is slowed or frozen by the global time multiplier, and what does it do to ROCK's hands, Heisenberg's `HavokTimingFix` and other native mods that read the multiplier?
