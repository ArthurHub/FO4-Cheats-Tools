# Changing actors

Status: ready-for-agent
Blocked by: [target](../target/spec.md), [inspect](../inspect/spec.md); the Teammate switch also by FO4-CommonLib's `Libxse-commonlib-sync` branch

Target » Actor: the picked actor's AI, state, factions, equipment and values, for any actor, the player's companion among them. The player's own values are [player-actor-values](../player-actor-values/spec.md)', the world's switches [world-toggles](../world-toggles/spec.md)'.

## Done when

A picked actor's AI is frozen, its faction changed, its equipment and actor values edited.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Inspect an actor | Actor values, factions, perks, inventory, equipment, active effects, AI package and procedure, combat target | New, FT |
| AI and combat | Enable, disable or freeze AI; start or stop combat; pacify; choose the package again, as the console's `evp` | New, FT |
| State | Normal, frozen, passive, invulnerable | New |
| Any faction | Relations and membership for any faction of the load order, beyond Player » Reputation's 22 | New, CT |
| Equipment | Inspect, add, remove, equip | New |
| Actor values and behavior | Actor values; aggression, confidence, assistance; a companion's SPECIAL, height and speed as any actor's | CT, New |
| Scale | Size | CT, New |
| Summon and go to | Bring any actor to the player, or the player to it | CT, New |
| Teammate | A spawned or picked actor as the player's teammate, a switch; not a companion | CT |

## Notes

- **Fusion Tools** inspects an actor as this ticket does (its Target / Actor page and Actor Lab's AI tab: the package, the procedure, the targets, `evp`, stop combat), and shows each actor value's base, permanent and current value; a slider here sets the current one, the other two in the help line.
- Why an actor does not run a package, or a perk does not fire: [conditions](../conditions/spec.md), on the same page once both are built.

## Decided

- **Teammate, not companion:** `Actor::SetPlayerTeammate` with the framework's `makePlayerAlly`, on for the session. The vanilla `FollowersScript.SetCompanion` is not used: it dismisses the current companion, and its teammate and dismiss steps cast to `CompanionActorScript`, which an ordinary NPC does not have, so the NPC is left half set.

## To verify first

- In the game: whether a teammate alone follows the player and takes commands (following may come from the companion alias's packages), and what of it a save keeps, which decides whether it is a [hold](../../../GLOSSARY.md). The help line says what it does.
