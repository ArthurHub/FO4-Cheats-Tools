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
- The quest browser: does `GetJournalTextForStageItem` give a stage's log entry on VR; what values of a quest's type field does the test load order have; does the player's quest target array give where the compass points, as `movetoqt` reads it; and do the engine calls the console's `startquest`, `stopquest`, `completequest`, `resetquest` and `setstage` make (in the VR exe) do from the DLL what the commands do? Milestone 13.
- FO4-CommonLib's `TESQuest::GetAliasedRef` uses ID 847223, which the address library's database names `DoGetAliasedRef(uint)` (VR `0x5DE170`); `GetAliasedRef(uint)` is 688914 (VR `0x5C7A20`). Which one does the function mean? Not used by milestone 13; checked before a feature reads an alias.
- Cheat Terminal's remainder: is the route of the pacify and Mysterious Stranger chances an actor value, a perk entry point or a game setting? Milestone 14a.
- Storage: which vanilla containers, in a cell the player never visits, hold personal storage, and how does one open from the panel while its cell is not loaded? Milestone 14b.
- Survival: are the Survival rules saved by the game, or game settings a load puts back; where do the cell respawn times' defaults live? Milestone 14c.
- Workshops: how is the workshop whose area the player is in found; which vanilla workshop script call adds a spawned actor to a workshop, and which takes it out again, for Remove? Milestone 14d.
- Companions: how is the companion with the player found; is Essential on a companion the actor's own flag the save keeps; does a vendor or companion brought to the player walk back by its own routine? Milestone 14e.
