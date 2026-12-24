# Weapon and armor inspectors

Status: ready-for-agent

## Done when

The held weapon's damage, fire rate and spread are changed and felt at the next shot, shown amber beside the plugin's value, and Reset puts them back; then the same for a chosen armor.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Weapon inspector | The held weapon's damage, fire rate, reload speed, recoil, spread, range, projectile, ammo and mods; edited live on the held weapon's own data, a hold of the session tracker. A changed value is amber with the plugin's value beside it, and Reset puts it back | New, PR |
| Armor inspector | The chosen armor's rating, resistances, weight and value; edited live on that armor's own data, shown and held as the weapon inspector's | PR |

## Notes

- **Whose data:** a modded weapon or armor takes its stats from its own instance data, built from its base record and its mods, so an edit goes there; the base record only where the item has no instance. An edit of the base would leave a modded gun in the hand as it was. Player » Cheats' weapon cheats already edit the held weapon this way (`src/areas/player/WeaponActions.cpp`).
- **Held, not saved:** each edit is a [hold](../../../GLOSSARY.md) in the framework's `game::saveHolds()`: taken back before a save and made again after it, ended by Reset and at a load, as the weapon cheats' are.
- **Why:** a weapon or armor mod's numbers tried in the game, without the console or xEdit: set a value, fire, see it. The armor's resistances read with Developer » Damage, which shows what each hit had resisted.
- **No repair:** ordinary weapons and armor have no condition in vanilla Fallout 4. The power armor worn is repaired on Player » Character.
- **The weapon first**, then the armor, worth less. Medium for the weapon, whose data and hold exist: a page and a value row per stat.
