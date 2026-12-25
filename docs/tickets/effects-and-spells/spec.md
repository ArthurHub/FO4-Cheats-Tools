# Effects and spells

Status: ready-for-agent

The effects on the player or the target, with their time left, and any spell of the load order given, cast or taken away.

## Done when

After a Jet, the player's page lists its effects with their magnitude and the seconds left, counting down; a perk-like ability of the load order is given to the player and to a picked actor, shows among their effects, and is taken away again.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Effects | Each active effect: its name, the spell or item it comes from and that one's plugin, its magnitude, its time left, and whether its conditions hold now | New |
| Spells | Every spell of the load order by type (abilities, diseases, addictions, the rest), found by name, editor ID or form ID: Give, Take away, Cast on it | New |

Two pages, each for the player and for the target: Player » Effects and Target » Effects, on one view, as the actor values are.

## Notes

- **Why:** a mod's effect that does not work, or does not end, is a question of what is active, from what, and for how long. A tester also wants an ability on, without the perk or the item that brings it.
- **What exists:** the framework's `getActiveEffects` and `castSpellOnSelf` (`core/game/Spells.h`); devbench's `effects` query, which reads the player's; Inspect's effect lines, with the name and the spell only; a page of an effect's conditions (`areas/conditions/`), which each row opens. FO4-CommonLib has `Actor::AddSpell` and `Actor::RemoveSpell`, tested on VR.
- **A spell given stays in the save**, so Give is persistent and Reset does not take it back.
- **Player » Character's Cure stays:** it does what a doctor does, the risk of a disease included.
- **From the load order:** the spells are read by a `common::BackgroundRead`, on the list the other indexes use (`FilteredList`), at the page's first showing.

## Decided

- **Ending one effect waits for FO4-CommonLib**, which has no function for it yet: the pages are built without it, and End is added once the engine's own dispel is in.
- **Take away only on the spells of the actor's own list.** Those its race and base record give cannot be taken from one actor, and say where they come from.

## To verify first

- In the game: that a spell cast on the player that is made to be fired or aimed does something with `castSpellOnSelf`; if not, Cast is offered only on those made for oneself.
