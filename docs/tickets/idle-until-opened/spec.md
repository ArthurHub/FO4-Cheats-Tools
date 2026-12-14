# Idle until opened

Status: ready-for-agent

The mod is safe to keep installed: until the player opens the panel it changes nothing in the game and runs as little as it can, and once the panel is open it reads what a page or the search needs when they need it. Today it hooks game code, registers event sinks and resets the player's state at every load, panel opened or not, and its first open reads every index of the load order at once.

## The rule

- **Before the panel is used** in a session (opened, or an action run from devbench): no hook in game code, no event sink, no write to the game, no scan of the load order, and no work each frame beyond what opening the panel needs.
- **What opening needs stays:** the main loop hook (the frame that opens the panel and reads flat's keys), the quick launch entry and the config page's buttons in Mods Config, the texts, the devbench tool, the config watcher.
- **At a load** the mod takes back only what it changed itself.
- **Once open:** an index of the load order is read when its page is first shown or when the search first needs it, not all at the first open.

## Done when

In a session where the panel is never opened, the log shows no hook installed and no index read, devbench's `cheats` answers `installed: false`, and god mode from the console (`tgm`) and the game speed another mod or the console set (`sgtm`) are still there after a save loads, as without the mod. The first open reads no index until a page or the search asks for one. A hook cheat turned on installs the hook then and works.

## What runs without the panel

Read from the code at `f305412`, the log of the VR test set, and devbench in the running game.

| What | Where | When | Effect | Issue |
| --- | --- | --- | --- | --- |
| God mode, immortality and no clip turned off | `areas/player/PlayerActions.cpp` `onSessionLoaded` | Every load | "Cleared whoever set them": the console's `tgm`, `tim` and `tcl`, which the game keeps across a load, are undone | [01](issues/01-load-resets-own-only.md) |
| Game speed set back to 1 | `areas/world/WorldActions.cpp` `onSessionLoaded` | Every load | Undoes the speed another mod or the console set | [01](issues/01-load-resets-own-only.md) |
| The perk entry-point detour | `PlayerModule::onGameDataLoaded` → `game::entry_points::install` | Game load | A 5-byte branch over `BGSEntryPoint::HandleEntryPoint`, which every perk entry point goes through, very often: one atomic load and one more call while no cheat is on. Another plugin that checks the function's first bytes before it hooks, as this one does, refuses | [03](issues/03-entry-point-hook-at-first-use.md) |
| `TESEquipEvent` and `TESActivateEvent` sinks | `areas/player/GameplayCheats.cpp` `onGameplayGameDataLoaded` | Game load | Every equip and every activation in the game calls the mod, which tests a flag | [02](issues/02-sinks-at-first-use.md) |
| The menu open and close sink | `GamePanel::onGameLoaded` | Game load | Every menu opening or closing calls the mod, which tests whether the panel is open | [02](issues/02-sinks-at-first-use.md) |
| The areas' frame hooks, the holds' `keep`, the held settings' check | `CheatsToolsFO4::onFrameUpdate` | Every frame | A dozen flag tests and player lookups, a mutex (Debug views' hit watch), a check every 500 ms, and Survival's check every second, which reads the difficulty in any save. devbench's perf: the mod's frame 0.03 ms a frame, the framework's own in it | [04](issues/04-idle-frame.md) |
| "no player data - noop" | `CheatsToolsFO4::onFrameUpdate` | Every 3 s at the main menu and loading screens | A log line at `info` | [04](issues/04-idle-frame.md) |
| "Debug views: damage off" | `HitReadout` `onHitReadoutSessionLoaded` | Every load | A log line for a readout that was never on | [01](issues/01-load-resets-own-only.md) |
| Factions' default relations | `areas/player/ReputationActions.cpp` `onReputationGameDataLoaded` | Game load | Reads 1153 factions' relation to the player, about 1 ms, read only | Kept |

The factions' defaults stay at game load: they are the plugins' values, and a save that loads replaces a faction's reactions with the saved ones, so they can only be read before the first load. It is the one read the mod does without the panel, and it changes nothing.

## What the first open runs

`GamePanel::open` tells every area module `onPanelOpened`, and each reads its index for the search: items, mods, perks, map markers, weathers, quests, NPCs. In the VR test set (vanilla and the DLC, 28 plugins) the log shows the panel opened at 15:51:26.868 and the last index read at 27.243: the game thread stops for about 375 ms at the first open (items 208 ms, mods 34 ms, NPCs about 90 ms). That grows with the load order. The markers are read again at the first open after each load.

Each view already reads its index the first time it asks (`ItemBrowserView::search` asks its host's `index()`), so `onPanelOpened` only moves that cost to the open: [05](issues/05-first-open-reads-on-demand.md).

## The framework

Not the mod's code, but in its DLL:

- VR: `VRControllersSuppressor` patches `IVRSystem`'s vtable (`GetControllerState`, `GetControllerStateWithPose`) at the first frame, for every mod on the framework, whether it suppresses input or not; every controller read of the game goes through it.
- Flat: `GameInput` hooks the input receivers (`MenuControls`, `PlayerControls`, `PlayerCamera`) at game load. Flat's open key needs it.
- Every frame: the controllers, haptics and VR UI updated, about 0.01 ms.

Lazy installs there are a framework change, for every mod on it: [06](issues/06-framework-input-hooks.md).

## Already lazy

The render and console capture hooks (`ensureInstalled`, `startCapture`), the hit event sinks of the Damage readout and devbench's hit watch, every index (read on its first ask), the panel's surface and ImGui canvas (made at the open), and the session tracker's work, which is an empty loop while nothing is held. devbench's state, which costs most of the frame while armed, is published only while devbench is in use.

## Decisions

- **Survival rules set in the config** count as using the mod: Survival's check runs only while a rule differs from Survival's own ([04](issues/04-idle-frame.md)).
- **The hook's install at run time** ([03](issues/03-entry-point-hook-at-first-use.md)): the hot patch, if every supported flat exe has the padding the VR one has; otherwise the install stays at game load, stated in ADR 0003.
- **Where the first search waits** ([05](issues/05-first-open-reads-on-demand.md)): at the search field's first focus.
- **The framework's input hooks** ([06](issues/06-framework-input-hooks.md)): done here, as a framework commit, last.
