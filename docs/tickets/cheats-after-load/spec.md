# Cheats after a load

Status: needs-triage

A setting that turns god mode on again after each load, for a player who tests by loading often.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| God mode after a load | Set in Mods Config: god mode turned on once the player is in the world after each load | FT |

## Notes

- **Why:** testing means loading often, and god mode is turned on again after each load; a test that dies before it is starts over.
- **The player asks** ([ADR 0002](../../adr/0002-operation-classes.md)): a load starts with the cheats off unless the player asks, and this setting, set for good in Mods Config, is the asking. God mode is then on as if pressed: On now lists it, Reset turns it off for the session.
- **When:** Fusion Tools turns it on once the player, the cell around it and the player's 3D are there and no loading menu is open, not at a new game, and calls `PlayerCharacter::SetGodMode` rather than running `tgm`, so a command waiting in a queue cannot land in another save. Player » Cheats' God mode calls `SetGodMode` already (`PlayerActions.cpp`).
- **What exists:** a checkpoint loaded from the panel keeps what was on (`SessionTracker::keepForOwnLoad`); the same path turns the setting's cheats on after any load.
- **Cost:** small: a config key and its row in the spec, and the turn-on after the load.

## Open questions

- God mode alone, or any switch the player chooses (a list of action ids in the config, Mods Config's row a choice of the switches)?
- A session the mod has not been used in runs next to nothing (`SessionTracker::inUse`): does the setting make every session in use, or only once it turns a cheat on?
- At a new game too, or only at a load, as Fusion Tools?
