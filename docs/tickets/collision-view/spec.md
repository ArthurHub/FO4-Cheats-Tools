# Collision view

Status: ready-for-human

Built: Developer » Debug views, Draw the collision: the shapes of what is near by their kind (static, physics, animated, zones), colored by their layer, buildings' meshes and the land too ([DebugViewsPage](../../design/design-system/components/DebugViewsPage/README.md)). VR only. Havok's own surface mesh of each shape is drawn, by the framework's `core/game/Collision.h`, so no code of CollisionVisualizerF4VR is in it. In Sanctuary, 200 bodies within 25 m cost about 1.2 ms a frame to draw.

## Left

- **The shapes' look**, in the headset: the layers' colors, and the lines' weight.
- **The frame rate**, in the headset in a busy settlement, with all four on.

## Later

- Constraints, centers of mass, the player's own controller.
