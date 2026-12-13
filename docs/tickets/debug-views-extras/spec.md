# Debug views extras

Status: needs-triage

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Collision view | The collision shapes of what is near, drawn by CollisionVisualizerF4VR while it is installed, as a debug view; how another mod turns its drawing on is not known yet | New |
| Markers | A Markers kind: the editor markers (XMarker, XMarkerHeading, idle and map markers), which have no 3D of their own, drawn at their place with their heading | New |
| Debug views on flat | The world views and the damage at the hit on flat Fallout 4: CommonFramework's debug draw carried to flat's draw host | New |

## Notes

- **Markers:** the editor markers are the invisible points the Creation Kit places for scripts and AI: an NPC walks to an XMarker, a heading marker gives the facing of what appears there, an idle marker is where an NPC stands and plays an idle, a map marker is where fast travel lands. Drawn in the game, they show a modder where a quest or an AI package sends things. The page already finds the nearby references and leaves the markers out (no 3D, no bounds), so the work is keeping them as their own kind and drawing each as a small shape with an arrow for its heading, in place of a box.
- **Debug views on flat:** the page's rows are disabled on flat because CommonFramework's debug draw (`vr/debug/DebugDraw.h`) is VR only; the views' drawing and the damage at the hit (`HitReadout`) are under `#ifdef ENABLE_FALLOUT_VR`. The work is the framework's: lines, boxes and billboard labels drawn by flat's draw host. Once it has them, bounds, axes, names and the damage at the hit work on flat with little change in the mod. The larger of the two, and worth it only as far as flat matters: flat has other tools for this, VR has none.
