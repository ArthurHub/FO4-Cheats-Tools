# Placing objects

Status: needs-triage
Blocked by: [pointing](../pointing/spec.md)

The load order's world objects placed at the pointed spot, seen where they will go before they are placed.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Objects | The load order's statics, movable statics, furniture, containers, activators, doors, lights and flora, by plugin and type, searchable | FT |
| Place with a preview | The object shown where it will go, at the pointed spot, turned with the thumbstick and set on the ground; a press places it, another drops it | FT |
| Remove | A placed object in the spawn registry, taken away by Remove spawned | New |

## Notes

- **Why:** a modder tries a piece of furniture, a workbench, a container or a light of their mod without building it: the workshop builds only what has a recipe, and only in a settlement. The console's `placeatme` puts it at the player's feet, facing where the player faces.
- **The preview:** Fusion Tools makes the preview a reference with no scripts and not persistent, takes its Havok away so nothing pushes it, moves it each frame, then makes the real one at the press and disables and deletes the preview. A save, a load, a menu or a change of cell drops it.
- **What exists:** the spawns' placing as the console's `placeatme` (`ScriptUtil::PlaceAtMeFunctionBase` in `ActorActions`, `PowerArmorActions`, `WorkshopActions`), the spawn registry, and pointing's ray and pointed spot. Items » Browser lists the inventory items: the world objects' list is new.
- **Class:** a placed object is in the save from then on, as a spawned NPC is; Remove spawned takes it away.
- **Cost:** large: a list of thousands of statics, the preview moved each frame, and the game's input held while placing.

## Open questions

- The statics are by far the most: all of them, or a plugin chosen first?
- The preview as a reference (`TESDataHandler::CreateReferenceAtLocation`, `TESObjectREFR::DetachHavok`, neither tagged for VR in FO4-CommonLib), or the debug draw's lines round the object's bounds, which needs no reference until the press?
- Turning with the thumbstick needs the game's input on that stick held off while placing (the framework's `vr/input` suppression); flat's keys and wheel as Fusion Tools'.
