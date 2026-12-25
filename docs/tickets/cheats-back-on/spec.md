# Cheats back on

Status: ready-for-agent

A row on the front page that turns on again, in one press, the cheats a load turned off.

## Done when

With two cheats and a debug view on, a save loaded from the game's menu, and a death's reload, leave them off and the front page offers them by name; one press turns them on and On now lists them.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Turn on again | A row in On now's place after a load: the switches that were on before it, by name, with one button | New |

## Notes

- **Why:** a load the mod did not start ends the session with every cheat off, and a player who dies with six on finds and presses six rows again.
- **What exists:** a checkpoint loaded from the panel keeps what was on (`SessionTracker::keepForOwnLoad` and `turnBackOn`), and Mods Config's God mode after a load (`bGodModeAfterLoad`) does it for god mode alone, after any save's load. Any other load goes through `SessionTracker::clear`, which forgets what was on.
- **The player asks** ([ADR 0002](../../adr/0002-operation-classes.md)): nothing comes back by itself; the press is the asking.
- **What it offers:** the switches `keepForOwnLoad` keeps, in the order they were turned on, less those on already, as god mode is with its setting. A temporary value (game speed) and a game setting edited on Developer » Game settings are not offered.
- **Costs nothing unused:** the list is kept in memory and does not put the session in use (`SessionTracker::inUse`); the press does.
- **A switch that cannot come back** (a companion's with no companion) is told in the result, with its reason; the others still turn on.

## Decided

- **Offered until it is pressed**, or until a load with other switches on replaces it. A second load with nothing turned on between keeps the offer, as a player may die twice in a row.
- **Not at a new game**, as with God mode after a load, **and not once the game quits:** it would turn cheats on in another character's save.
- **No setting that brings all of them back by itself:** the row is one press.
