# Collision view

Status: ready-for-agent

Developer » Debug views: the collision shapes of what is near, drawn by the mod itself, what [CollisionVisualizerF4VR](https://github.com/brunocatani/CollisionVisualizerF4VR) shows, with no other mod installed.

## Done when

On VR, with the view on, the collision of the objects, the actors and the triggers near the player is drawn round them in its layer's color, moving with them, and the frame rate holds in a busy settlement.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Collision | The physics bodies within the views' range: spheres, capsules, convex shapes and compounds as their shape, any other as its box | New |
| What is shown | Static, moving and keyframed bodies, and triggers, each its own switch; colored by collision layer, the layer's name on the label | New |

## Notes

- **Why:** a mod's object that cannot be walked through, falls through the floor or cannot be picked up has a collision that is missing, off its mesh or on the wrong layer, which nothing in the game shows.
- **Built in, not driven:** CollisionVisualizerF4VR has no interface for another mod; writing its INI would change its player's own setting. With both installed, each draws on its own.
- **What is taken from it:** how it reads the world's bodies and shapes (`WorldAccess`, `ShapeGeometry`, `BodyFilter`): Havok's memory read on the game thread alone and guarded, copied, the shapes built on a worker and kept. Not its Submit hook, shaders, config or input: the framework's debug draw draws the shapes (`mesh`, `capsule`, `sphere`, `boxObb`), and its `RE::CollisionLayers` names the layers.
- **Where:** the reading of bodies and shapes is game code any mod can use, so it goes in the framework (`core/game`); the mod keeps the view, its switches and texts. A framework commit.
- **Limits:** a compressed mesh or a height field, as buildings and the land have, is a box there, and here at first. The debug draw takes 32,768 lines a frame for every view together, so the nearest bodies come first and the rest as boxes.
- **License:** its code is used with its author's permission (Bruno Catani, given to this mod's author, December 2026). Credited in the README, as is [Adam Hynek's `collviz`](https://github.com/adamhynek/collviz), from which its convex hull triangulation is ported: that part's license is checked before it is copied.
- **Later:** constraints, centers of mass, the player's own controller.

## To verify first

- The body and shape layouts of FO4-CommonLib (`hknpWorld`'s bodies, `GetBodyArrayGuarded`; `hknpShape`'s `GetType`, `CalcAabb`, `GetSupportVertices`) on VR, against the visualizer's reading, in the game.
