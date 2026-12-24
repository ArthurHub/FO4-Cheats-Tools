# Pointing

Status: ready-for-agent
Blocked by: [target](../target/spec.md)

The controller ray picks a thing in the world and gives the pointed spot, where things spawn and the player goes. On flat, the mouse and the crosshair take its place.

## Done when

A reference is picked with the ray; an item and an NPC spawn at the pointed spot; the player teleports there.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Pick | The ray picks a reference into the target bar, and makes it the console's selection | New, PALM |
| Pick what is not seen | Markers, invisible references (an effect's mesh only, culled), trigger volumes and collision with no mesh picked too, where a switch allows it; a second press on the same spot goes to the next reference behind | FT |
| Spawn in the world | An item at the pointed spot ([ItemBrowser](../../design/design-system/components/ItemBrowser/README.md)) | New |
| Add to what is pointed at | An item added to a container or follower pointed at | PALM |
| NPCs where pointed | At the pointed spot, or beside the pointed actor; in place of Cheat Terminal's spawn and fighter grenades (an ally, taken away by Remove spawned, no timer) | New, CT |
| Placed where pointed | Items » Power armor's set and World » Workshops' settlers and workbenches at the pointed spot, where they now go in front of the player | GME, CT |
| Teleport to the pointed spot | A blink to where the ray hits; in place of Cheat Terminal's Position | New |
| Companion as the pointed actor | Actors » Companions acts on the companion with the player, or the actor pointed at | CT |

## Decided

- **One gesture:** a Point button starts aiming, the trigger picks or places, B cancels. Picking, spawning and the teleport all use it.
- **Where a spawn goes** is one choice for every spawn, In front of me or Where I point; the second aims after the press.

## Notes

- **The ray** is the framework's `game::castRay` (`core/game/RayCast.h`): what the hand points at in the physics world, with the reference of what it hit. Its engine calls are tagged tested on VR; the ray from the hand is tried in the game first.
- **What Fusion Tools picks:** the console's own pick at the mouse (`CalculateConsolePickRefs`, flat addresses in the Fallout4 library's `fusion-tools-fo4_RE_REFERENCE.md`), its list filtered, nearest first: not deleted or disabled, in an attached cell, not the player unless allowed, not invisible unless allowed. With hidden things shown, the boxes of markers and volumes and a collision ray compete for the nearest hit. On flat, that pick may be the mouse's; on VR the ray's hit comes first.
- **Precombined geometry** has no reference of its own: the hit is the cell's combined mesh. Fusion Tools keeps it as a geometry hit and draws its bounds; here it would name what was hit, with no target actions.
