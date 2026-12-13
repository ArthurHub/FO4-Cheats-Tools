# Weapon and armor inspectors

Status: needs-triage

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Weapon inspector | The held weapon's damage, fire rate, reload speed, recoil, spread, range, projectile, ammo and mods; edited live on the held weapon's own data, a hold of the session tracker. A changed value is amber with the plugin's value beside it, and Reset puts it back | New, PR |
| Armor inspector | The chosen armor's rating, resistances, weight and value; edited live on that armor's own data, shown and held as the weapon inspector's | PR |
| Condition | Repair the equipped items; set the health of each power armor piece | New |

## Notes

- **Whose data:** a modded weapon or armor takes its stats from its own instance data, built from its base record and its mods, so an edit goes there; the base record only where the item has no instance. An edit of the base would leave a modded gun in the hand as it was. Player » Cheats' weapon cheats already edit the held weapon this way (`src/areas/player/WeaponActions.cpp`).
- **Held, not saved:** each edit is a [hold](../../../GLOSSARY.md) in `CheatHolds`: taken back before a save and made again after it, ended by Reset and at a load, as the weapon cheats' are.
- **Why:** a weapon or armor mod's numbers tried in the game, without the console or xEdit: set a value, fire, see it. The armor's resistances read with Developer » Damage, which shows what each hit had resisted.
- **Condition:** ordinary weapons and armor have no condition in vanilla Fallout 4, so Repair matters only with a mod that adds wear. A power armor piece's health is the part the game has; it may fit Items » Power armor better than this page.
- **Cost:** medium for the weapon inspector, whose data and hold exist: a page and a value row per stat. The armor inspector about the same, worth less. Power armor pieces' health cheap.
