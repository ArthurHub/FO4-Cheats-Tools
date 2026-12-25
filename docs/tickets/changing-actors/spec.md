# Changing actors

Status: ready-for-agent

Built: the picked actor's place, fight, teammate switch, behavior and size (Target » Actor, [ActorPage](../../design/design-system/components/ActorPage/README.md)), its factions and any faction's relation with the player (Target » Factions, [FactionsPage](../../design/design-system/components/FactionsPage/README.md)), what it carries (Target » Inventory, [InventoryPage](../../design/design-system/components/InventoryPage/README.md)), its actor values (Target » Actor values), and its package, fight, effects and perks in Inspect. What is not built is stopping one actor's AI.

## Done when

A picked actor's AI is off and on again by a switch on Target » Actor.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| AI | The actor's AI off, the actor frozen where it is, a switch; World » Toggles stops everyone's | New, FT |

## Decided

- **Through the engine's own function**, `Actor::SetProcessMe` (`Actor.EnableAI`'s), which comes with FO4-CommonLib; a Papyrus call is not used for it.
- **On for the session:** a temporary action, one actor at a time, put back as it goes off, as the pick changes to another actor it is turned on for, at Reset and at a load.
- **Teammate is a plain flag the game saves.** It makes the actor's allies and enemies the player's and has it fight beside the player; it does not make it follow or come along through a door, which is the companion's packages.
- **The package's procedure is not shown:** the game's data has no name for it.

## To verify first

- In the game: whether a save keeps the AI off, which decides whether it is a [hold](../../../GLOSSARY.md).
