# Event sinks registered at first use

Type: task
Status: ready-for-agent

At game load the mod registers three sinks that every player pays for, panel opened or not: `TESEquipEvent` and `TESActivateEvent` for Infinite items and Instant terminals (`areas/player/GameplayCheats.cpp` `onGameplayGameDataLoaded`), and the menu open and close sink of `GamePanel::onGameLoaded`. Each tests a flag and returns, on every equip, activation and menu change of the game.

## Fix

- Each gameplay sink is registered the first time its cheat turns on, once, and left registered, as the Damage readout's hit sink is (`HitReadout`'s `turn`): its flag still decides whether it acts. Registering on the game thread during play is what the readout and devbench's hit watch already do.
- `GamePanel` initializes its menu handler at the first open instead of at game load. The listener stays as it is: it acts only while the panel is open.
- `onGameplayGameDataLoaded` goes, or keeps nothing to do.

## Check

A session with the panel never opened: the log has no sink registered (log one line where each registers). Infinite items on: an aid item used comes back. Instant terminals on: a terminal opens unlocked. The panel open, the main menu or a loading screen closes it as before.
