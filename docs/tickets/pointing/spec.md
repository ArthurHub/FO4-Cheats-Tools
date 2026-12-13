# Pointing

Status: needs-triage
Blocked by: [target](../target/spec.md)

The controller ray picks a thing in the world and gives the pointed spot, where things spawn and the player goes. On flat, the mouse and the crosshair take its place.

## Done when

A reference is picked with the ray; an item and an NPC spawn at the pointed spot; the player teleports there.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Pick | The ray picks a reference into the target bar, and makes it the console's selection | New, PALM |
| Spawn in the world | An item at the pointed spot; its control decided then, as the framework has no menu on a button ([ItemBrowser](../../design/design-system/components/ItemBrowser/README.md)) | New |
| Add to what is pointed at | An item added to a container or follower pointed at | PALM |
| NPCs where pointed | At the pointed spot, or beside the pointed actor; in place of Cheat Terminal's spawn and fighter grenades (an ally, taken away by Remove spawned, no timer) | New, CT |
| Placed where pointed | Items » Power armor's set and World » Workshops' settlers and workbenches at the pointed spot, where they now go in front of the player | GME, CT |
| Teleport to the pointed spot | A blink to where the ray hits; in place of Cheat Terminal's Position | New |
| Companion as the pointed actor | Actors » Companions acts on the companion with the player, or the actor pointed at | CT |

## Notes

- The ray is the one part of phase 3 that needs an address of its own: checked in the game with devbench first.
