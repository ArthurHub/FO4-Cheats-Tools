# Changing actors

Status: needs-triage
Blocked by: [target](../target/spec.md), [inspect](../inspect/spec.md)

Target » Actor: the picked actor's AI, state, factions, equipment and values, for any actor, the player's companion among them; and World » Toggles.

## Done when

A picked actor's AI is frozen, its faction changed, its equipment and actor values edited.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Inspect an actor | Actor values, factions, perks, inventory, equipment, AI package, combat target | New |
| AI and combat | Enable, disable or freeze AI; start or stop combat; pacify | New |
| State | Normal, frozen, passive, invulnerable | New |
| Any faction | Relations and membership for any faction of the load order, beyond Player » Reputation's 22 | New, CT |
| Equipment | Inspect, add, remove, equip | New |
| Actor values and behavior | Actor values; aggression, confidence, assistance; a companion's SPECIAL, height and speed as any actor's | CT, New |
| Scale | Size | CT, New |
| Summon and go to | Bring any actor to the player, or the player to it | CT, New |
| Companion | A spawned or pointed actor as a teammate or a companion, if the game allows it without a quest of the mod | CT |
| Player » Actor values | Every actor value of the player, a slider each | New |
| World » Toggles | AI, combat AI, detection, grass and the like, with their state shown | New |
| Clear the area | Kill, pacify or resurrect every actor near the player, after a question | New |

## Open questions

- Which route makes any actor a teammate or a companion without a quest of the mod's own: `Actor::SetPlayerTeammate` (VR `0x140DF7E60`) or the vanilla Followers quest script? What does the teammate then do (follow, take commands)?
