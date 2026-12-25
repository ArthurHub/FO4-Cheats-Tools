# Placing objects

Status: ready-for-agent

## Done when

On VR, a piece of furniture of a mod is chosen, its box turned and set at the pointed spot, placed by a press and dropped by another; Remove spawned takes it away.

The load order's world objects placed at the pointed spot, seen where they will go before they are placed.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Objects | The load order's statics, movable statics, furniture, containers, activators, doors, lights and flora, by plugin and type, searchable | FT |
| Place with a preview | The object's box shown where it will go, at the pointed spot, turned with the thumbstick and set on the ground; a press places it, another drops it | FT |
| Remove | A placed object in the spawn registry, taken away by Remove spawned | New |

## Notes

- **Why:** a modder tries a piece of furniture, a workbench, a container or a light of their mod without building it: the workshop builds only what has a recipe, and only in a settlement. The console's `placeatme` puts it at the player's feet, facing where the player faces.
- **The preview:** Fusion Tools makes the preview a reference with no scripts and not persistent, takes its Havok away so nothing pushes it, moves it each frame, then makes the real one at the press and disables and deletes the preview. A save, a load, a menu or a change of cell drops it.
- **What exists:** the spawns' placing as the console's `placeatme` (`ScriptUtil::PlaceAtMeFunctionBase` in `ActorActions`, `PowerArmorActions`, `WorkshopActions`), the spawn registry, and pointing's gesture and pointed spot (`areas/pointing/`: `aim`, `placeWhere`). Items » Browser lists the inventory items: the world objects' list is new.
- **Class:** a placed object is in the save from then on, as a spawned NPC is; Remove spawned takes it away.
- **Cost:** large: a list of thousands of statics, the preview moved each frame, and the game's input held while placing.

## Decided

- **The preview is a box first:** the debug draw's lines round the object's bounds, with an arrow for its facing; nothing is in the world until the press. VR only, as the debug draw is. The object itself as the preview (`TESDataHandler::CreateReferenceAtLocation`, `TESObjectREFR::DetachHavok`) can come later, once their VR addresses are checked.
- **Statics ask for a plugin first**; the type chosen at the start is another one.
- **The thumbstick** is held off the game while placing by the framework's `vr/input` suppression, which still gives the mod its value.
