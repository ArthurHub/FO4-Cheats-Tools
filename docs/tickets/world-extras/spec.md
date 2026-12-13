# World extras

Status: needs-triage

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Reset a cell | Respawn its actors and items | New |
| Game speed | Slow motion down to a freeze, while the player moves. The engine's global time multiplier, the one VATS uses (`BSTimer::SetGlobalTimeMultiplier`, VR `0x141B96320`; the console's `sgtm`). At 0 the game's time stops while frames go on | New |

## Open questions

- Does the player move while the world is slowed or frozen by the global time multiplier, and what does it do to ROCK's hands, Heisenberg's `HavokTimingFix` and other native mods that read the multiplier?
