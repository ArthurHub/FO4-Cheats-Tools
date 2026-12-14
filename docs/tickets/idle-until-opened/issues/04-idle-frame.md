# Nothing each frame until the panel is used

Type: task
Status: ready-for-agent

`CheatsToolsFO4::onFrameUpdate` runs every area module's `onFrameUpdate`, the holds' `keep` and the held settings' check every frame, panel opened or not. Each is a flag test or an empty loop, but together they are a dozen player lookups, a mutex (Debug views' hit watch, `onDebugViewsFrameUpdate`), a check every 500 ms, and Survival's check every second, which reads the difficulty in any save (`onSurvivalFrameUpdate`). devbench's perf in the VR test set: 0.03 ms a frame for the mod's frame, the framework's own in it. At the main menu and loading screens it also logs "no player data - noop" at `info` every 3 s.

## Fix

- The mod is **in use** in a session from the panel's first open or the first action run (a run listener on the registry, which catches devbench's runs and a favorite's too), and while a run is pending. It stops being in use at a load the mod did not start, with the panel closed, as the session tracker clears.
- Until it is in use, the frame does only what opening needs: the saves' names handed to the registry, `ActionRegistry::update` (nothing without a pending run), and `GamePanel::onFrameUpdate` (flat's keys, a quick launch's open). The modules' frame hooks, the holds and the held settings wait.
- Survival's check also runs while a config rule differs from Survival's own: a setting the player made, World » Survival or Mods Config, to be written in every Survival save (the spec's open question). With every rule at Survival's own it does not read the game.
- Debug views' frame counter takes its mutex only while devbench's hit watch is registered.
- "no player data - noop" logs at `trace`.

## Check

devbench's perf with the panel never opened: the mod's frame at the framework's alone. The panel opened, or a devbench `run`: the cheats that act each frame (Infinite ammo, Freeze the time of day, Hold the weather) work.
