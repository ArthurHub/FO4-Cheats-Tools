# Missing models

Status: needs-triage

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

## Open questions

- `BSResource::GetOrCreateStream` on VR: its address checked in the game before use.
- Missing textures (the purple ones): each texture of a reference's 3D checked the same way? Many more files a reference, so a page of its own or a pick's inspection ([inspect](../inspect/spec.md)) more than a kind of the views.
