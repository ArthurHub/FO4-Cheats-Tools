# Open questions

The decisions the design leaves open. A recommendation, where there is one, is a proposal to review. What is decided is in the other documents.

## DLL only

Each is answered by the mod's own DLL in the game, at the milestone named.

- **The entry-point hook.** Holds in Fallout 4 VR: installed at the first load, the result written through the pointer the engine's tables give, with every entry point watched and the game steady; a VR player's shots take no cone of fire, so no spread is flat's alone. It holds in flat 1.11.240 too, its tables found from the same code. Each cheat's entry point is read at each event but two: the cone of fire as a weapon is equipped, the stored criticals' count as the player's perk entries change. If it does not hold, its cheats' rows are disabled, saying why, and any other route (a perk the DLL makes at runtime) is a decision of its own. Milestone 11.
- **Always legendary drops and infinite items.** Cheat Terminal's always legendary raises five vanilla globals (its perk fragment's `SetValue`): `ChanceLegendary`, `LL_EpicChance_Standard`, `LL_EpicChance_VendorBase`, `LL_EpicChance_Armor_Boss` and `LL_ChanceNone_PowerArmorMod` (0, 10, 10, 50 and 50 in the game). `ChanceLegendary` at 100 left five placed leveled Raiders plain: whether it makes the game's own spawns legendary (a cell that respawns) is open, and which items infinite items brings back (aid, not quest items). Milestone 11.
- **No sway in VR.** Through a scope the game asks for the player's scope stability each frame and the hook sets it, but VRto3D's still controllers showed no sway with the cheat off: whether a real headset's scope sways, and so whether No sway has a row in VR, is checked there. Milestone 11.
- **Instantly unlocked terminals.** Found in VR: activating a locked terminal evaluates `kGetPlayerGateHacking` and `kModHackingGuesses` for the player, no entry point carries the terminal, and the hacking game opens in `TerminalMenu`; once unlocked and activated again, the terminal opens to its menu with no hacking. Open: finding the terminal in use from the DLL (`BGSTerminal::IsTerminalRefInUse` over the terminals near the player). Milestone 11.
- **Re-enabling Survival.** How Cheat Terminal does it: its script sets a global of its own and a quest stage, and the rest is not clear without decompiling it. Checked when milestone 14c starts; a script of Cheat Terminal's own is not carried.
- **The player's height.** Setting the player's scale (`TESObjectREFR::SetScale`) holds and reads back, but in VR the headset drives the view and FRIK's body does not follow it, so milestone 4 leaves Height out. Open: whether FRIK or the engine can scale the body and the eye height together, and whether that is worth a row.
- **The item browser's checks.** The groups' keywords, the bobbleheads' (`BobbleheadKeyword`), a weapon's ammo and magazine, and the plugin of an item in a light plugin under Daytripper are checked in the game with devbench's items.
- **An actor as a companion.** `Actor::SetPlayerTeammate` (VR `0x140DF7E60`) makes any actor a teammate; a full companion goes through the vanilla Followers quest script. Which of them takes any actor without a quest of the mod's own, and what the teammate does (follows, takes commands). Milestone 18, as an action on a picked or spawned actor; milestone 6's Spawn as has no Companion.

## Survival mode

- What Survival blocks of what the mod does, in a Survival save: console commands run by the mod and the console tab, teleporting. Save here (Checkpoints) is a console `save` with a name, offered in a Survival save too, the mod not keeping the game's bed-only rule (whether the engine takes a console save there is checked in a Survival save), where `Game.RequestSave` (no name) is what Cheat Terminal's save uses; the console can be allowed through the vanilla setting `bEnableConsoleMenuDuringSurvival`, as Cheat Terminal does. Milestone 2 has the console refuse in a Survival save unless `bConsoleInSurvival` is on, and then sets that setting for the session if the Survival save of the test setup shows the engine needs it. The player's cheats (milestone 4) work in Survival, as the DLL's own changes; god mode and immortality through the VR settings that force them, as the engine ignores their flags there. Go (milestone 5) works in Survival with no setting, as the DLL's move; only the console route would need it allowed.

## Game speed

- The global time multiplier works down to a freeze ([Game speed](backlog.md#world)). Still to try: whether the player moves while the world is slowed or frozen, and what it does to ROCK's hands, Heisenberg's `HavokTimingFix` and other native mods that read the multiplier.

## Feasibility

- Inspecting Papyrus state, animation-graph variables and game events on Fallout 4 VR: what the engine exposes and at what cost.
- CommonLibF4VR's `TESDataHandler::GetRuntimeData()` returns offset `0xFF0` on VR too, inside `loadedMods`, where the VR struct has its runtime data (`blockSave`, `saveLoadGame`) at `0x17C0`. Not used by the mod yet; checked before anything reads it.
- The damage readout: whether Fallout 4 VR fills the hit data of `TESHitEvent` (`usesHitData`) for every hit, and what a beam weapon reports (a note in the reference library says 0). Milestone 12.
- The quest browser: whether a stage's log entry text is in the quest's runtime data or only in the plugin; the values of a quest's type field; how the shown objective's target, where the compass points, is read (its alias); and whether starting, stopping, completing and resetting a quest from the DLL match the console's `startquest`, `stopquest`, `completequest` and `resetquest`. Milestone 13.
- Cheat Terminal's remainder, the player: the route of the pacify and Mysterious Stranger chances (an actor value, a perk entry point or a game setting). Milestone 14a.
- Storage: which vanilla containers, in a cell the player never visits, hold personal storage, and how one opens from the panel while its cell is not loaded (the activation a container in the world uses may need its cell). Milestone 14b.
- Survival: whether the Survival rules are saved by the game or are game settings a load puts back; the cell respawn times' defaults and where they live. Milestone 14c.
- Workshops: how the workshop whose area the player is in is found; the vanilla workshop script's call that adds a spawned actor to a workshop, and the one that takes it out again, for Remove. Milestone 14d.
- Companions: how the companion with the player is found; whether Essential on a companion is the actor's own flag that the save keeps; whether a vendor or companion brought to the player walks back by its own routine. Milestone 14e.
