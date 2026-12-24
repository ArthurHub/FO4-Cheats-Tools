# Markers and volumes

Status: ready-for-agent

Developer » Debug views: the references with no 3D of their own, drawn in the world. VR only, as the page's views are.

## Done when

An XMarker shows at its place with its heading, a trigger volume as its box, turned as it is, and a precombined reference as its box, each kind its own switch.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Markers | A Markers kind: the editor markers (XMarker, XMarkerHeading, idle and map markers), which have no 3D of their own, drawn at their place with their heading | New, FT |
| Volumes and precombined | The trigger volumes and the precombined references, which have no 3D of their own either, drawn as their boxes | FT |

## Notes

- **Markers:** the editor markers are the invisible points the Creation Kit places for scripts and AI: an NPC walks to an XMarker, a heading marker gives the facing of what appears there, an idle marker is where an NPC stands and plays an idle, a map marker is where fast travel lands. Drawn in the game, they show a modder where a quest or an AI package sends things. The page already finds the nearby references and leaves the markers out (no 3D, no bounds), so the work is keeping them as their own kind and drawing each as a small shape with an arrow for its heading, in place of a box.
- **Volumes and precombined:** a trigger volume is a box a quest, a trap or a scene fires on when the player enters it (`ExtraPrimitive`); a precombined reference's geometry is in its cell's combined mesh, so the reference has no 3D. Fusion Tools draws the three (markers: a static flagged a marker, or a reference with no 3D that is not a static, a static collection or a movable static; volumes; precombined: no 3D in a cell with combined objects) as boxes within 4096 units, at most 512, their labels within 1536. FO4-CommonLib answers each, tested on VR: `TESObjectREFR::IsMarker`, `GetMultiBoundHalfExtent` for a volume's box, `TESObjectCELL::IsCombinedObjectRef`.
- **Not on flat:** the framework's debug draw is VR only, and flat has other tools for this. Carrying it to flat's draw host is not planned unless flat players ask.
