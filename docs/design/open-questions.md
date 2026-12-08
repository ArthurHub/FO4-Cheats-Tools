# Open questions

The decisions the design leaves open. A recommendation, where there is one, is a proposal to review. What is decided is in the other documents.

## DLL only

Each is answered by the mod's own DLL in the game, at the milestone named.

- **The entry-point hook.** Whether one detour on `BGSEntryPoint::HandleEntryPoint` holds in Fallout 4 VR, and where each entry point's result lives, for the cheats that are perk entry points ([How the cheats work](features.md#how-the-cheats-work)). The address and a clean prologue are checked; milestone 11 starts by trying the detour.
- **Loading a checkpoint.** Whether the console's `load "<name>"`, run by the DLL with the panel minimized, loads a named save in Fallout 4 VR, how the mod learns the load is its own so it keeps on what is on (the cheats, the overrides, the debug views, the game settings it sets), and where a save's place and game time come from for the list. Milestone 10.
- **One-shot kill and Difficulty.** Whether the outgoing damage multiplier one-shot kill holds is the difficulty's game setting that World » Difficulty's Damage you deal sets (`fDiffMultHPByPC…`): if it is, the cheat holds it and puts back the slider's value when off, and the slider is disabled while it is on. Milestone 11.
- **Always legendary drops and infinite items.** How an enemy that can be legendary is made one without Cheat Terminal's script (the legendary quest's chance, or its spawn), and which items infinite items brings back (aid, not quest items). Milestone 11.
- **One-shot kill and perfect stealth without the hook.** Whether the outgoing damage multiplier covers explosions, and whether the detection toggle is close enough: it stops every actor detecting anyone, not only the player. If not, the cheat joins the hook. Milestone 11.
- **A keyword added at runtime.** Whether the save keeps a keyword the DLL adds to the player, as power armor never breaks does with `PowerArmorPreventArmorDamageKeyword`. If it does, the cheat removes it before a save. Milestone 11.
- **Re-enabling Survival.** How Cheat Terminal does it: its script sets a global of its own and a quest stage, and the rest is not clear without decompiling it. Checked when milestone 14c starts; a script of Cheat Terminal's own is not carried.
- **The player's height.** Setting the player's scale (`TESObjectREFR::SetScale`) holds and reads back, but in VR the headset drives the view and FRIK's body does not follow it, so milestone 4 leaves Height out. Open: whether FRIK or the engine can scale the body and the eye height together, and whether that is worth a row.
- **The item browser's checks.** The groups' keywords, the bobbleheads' (`BobbleheadKeyword`), a weapon's ammo and magazine, and the plugin of an item in a light plugin under Daytripper are checked in the game with devbench's items.
- **An actor as a companion.** `Actor::SetPlayerTeammate` (VR `0x140DF7E60`) makes any actor a teammate; a full companion goes through the vanilla Followers quest script. Which of them takes any actor without a quest of the mod's own, and what the teammate does (follows, takes commands). Milestone 18, as an action on a picked or spawned actor; milestone 6's Spawn as has no Companion.

## Survival mode

- What Survival blocks of what the mod does, in a Survival save: console commands run by the mod and the console tab, teleporting. Save here (Checkpoints) is a console `save` with a name, disabled in a Survival save, where `Game.RequestSave` (no name) is what Cheat Terminal's save uses; the console can be allowed through the vanilla setting `bEnableConsoleMenuDuringSurvival`, as Cheat Terminal does. Milestone 2 has the console refuse in a Survival save unless `bConsoleInSurvival` is on, and then sets that setting for the session if the Survival save of the test setup shows the engine needs it. The player's cheats (milestone 4) work in Survival, as the DLL's own changes; god mode and immortality through the VR settings that force them, as the engine ignores their flags there. Go (milestone 5) works in Survival with no setting, as the DLL's move; only the console route would need it allowed.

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
