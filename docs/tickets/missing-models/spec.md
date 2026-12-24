# Missing models

Status: ready-for-agent

## Done when

A reference whose model no file or archive holds is marked at its place with the model's path; a precombined, disabled or not yet loaded one is not.

Developer » Debug views: the references near the player whose model is missing, so the game shows nothing where they are.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Missing models | A kind of Debug views: the loaded references whose base names a model no loose file or archive holds, drawn as a marker at their place, with the model's path | FT |

## Notes

- **Why:** a mod with a wrong path or an archive not loaded places things that are not there: a door, a workbench, a container a quest needs, with nothing in the game saying why. xEdit can check the paths only with the files at hand; the game knows at a look.
- **Not every reference without 3D lacks a model:** a precombined one (its geometry is the cell's combined mesh), a marker, a disabled one, one not yet loaded. Fusion Tools leaves those out, then opens the model file for the rest (`BSResource::GetOrCreateStream`), at most 512 a scan.
- **What exists:** Debug views' scan of the nearby references (the framework's `game::findReferencesNear`, `core/game/Places.h`), its kinds and their colors (`debugviews/ReferenceSelection.h`), and the drawing of bounds and names.
- **Cost:** small to medium: one more test for a reference with no 3D, a file opened for each, kept by path for the session.

## Decided

- **A kind of Debug views**, drawn live as the others. The views look again every 250 ms, so a path's answer is kept for the session and the files opened a frame are capped.
- `ReferenceSelection` leaves out references with no 3D, the ones this kind is for: they are kept for it.
- **Textures are not checked for an area**, too many files: Target » Inspect lists those of the picked reference's 3D that no loose file or archive holds, by path (the purple ones), with what checks a model's file here.

## To verify first

- `BSResource::GetOrCreateStream` on VR, in the game, with a file in an archive, a loose one and a missing one.
- A precombined reference is told by `TESObjectCELL::IsCombinedObjectRef` (tested on VR): that it answers so for each reference with no 3D of a cell with combined objects. Fusion Tools reports one whose file exists as "3D not attached".
