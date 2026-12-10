# Open questions

The decisions the design leaves open, each a question and the milestone that answers it. A recommendation, where there is one, is a proposal to review. What is found or decided is in the other documents.

## DLL only

Each is answered by the mod's own DLL in the game, at the milestone named.

- **Always legendary drops' spawns.** Does `ChanceLegendary` at 100 make a plain enemy legendary? It is the legendary chance (`LTPC`) of about 40 leveled NPCs with a legendary template (`LTPT`), as `LvlRaiderMixed`: ten of those spawned with the cheat on and off tell. Milestone 11.
- **Re-enabling Survival.** How does Cheat Terminal's script turn Survival back on, past its own global and quest stage? Milestone 14c; a script of Cheat Terminal's own is not carried.
- **The player's height.** Can FRIK or the engine scale the VR body and the eye height together, and is that worth a row? ([Height](backlog.md#player))
- **An item in a light plugin.** Does the item browser name the plugin of an item in a light plugin under Daytripper?
- **An actor as a companion.** Which route takes any actor without a quest of the mod's own, `Actor::SetPlayerTeammate` (VR `0x140DF7E60`) or the vanilla Followers quest script, and what does the teammate do (follow, take commands)? Milestone 18.

## Survival mode

- Does the engine need `bEnableConsoleMenuDuringSurvival` for the console commands the mod runs in a Survival save, which `bConsoleInSurvival` sets for the session?

## Game speed

- Does the player move while the world is slowed or frozen by the global time multiplier ([Game speed](backlog.md#world)), and what does it do to ROCK's hands, Heisenberg's `HavokTimingFix` and other native mods that read the multiplier?

## Feasibility

- What does the engine expose of Papyrus state, animation-graph variables and game events on Fallout 4 VR, and at what cost?
- Where is `TESDataHandler`'s runtime data on VR? FO4-CommonLib's `GetRuntimeData()` returns `0xFF0`, inside `loadedMods`, where the VR struct has it at `0x17C0`; checked before the mod reads it.
- Does Fallout 4 VR fill the hit data of `TESHitEvent` (`usesHitData`) for every hit, with the damage after resistance, the limb and the critical and sneak flags, and what does a beam weapon report? Milestone 12. Where it falls short, the milestone stops for a decision on a hook on `Actor::ProcessDamageFrame`, a VR address of its own.
- Do the base records carry their object bounds (OBND) on Fallout 4 VR, for the debug views' boxes? Milestone 12.
- The quest browser: is a stage's log entry text in the quest's runtime data or only in the plugin; what are the values of a quest's type field; how is the shown objective's target (its alias) read; and do starting, stopping, completing and resetting a quest from the DLL match the console's `startquest`, `stopquest`, `completequest` and `resetquest`? Milestone 13.
- Cheat Terminal's remainder: is the route of the pacify and Mysterious Stranger chances an actor value, a perk entry point or a game setting? Milestone 14a.
- Storage: which vanilla containers, in a cell the player never visits, hold personal storage, and how does one open from the panel while its cell is not loaded? Milestone 14b.
- Survival: are the Survival rules saved by the game, or game settings a load puts back; where do the cell respawn times' defaults live? Milestone 14c.
- Workshops: how is the workshop whose area the player is in found; which vanilla workshop script call adds a spawned actor to a workshop, and which takes it out again, for Remove? Milestone 14d.
- Companions: how is the companion with the player found; is Essential on a companion the actor's own flag the save keeps; does a vendor or companion brought to the player walk back by its own routine? Milestone 14e.
