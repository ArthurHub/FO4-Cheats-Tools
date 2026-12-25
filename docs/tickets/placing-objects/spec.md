# Placing objects

Status: ready-for-human

Built: World » Objects, the load order's statics, movable statics, furniture, containers, activators, doors, lights and flora ([ObjectsPage](../../design/design-system/components/ObjectsPage/README.md)); a press on one has the player point at its place, its box and front shown there and turned with the thumbstick, the mouse's wheel on flat, until the trigger places it; Actors » Spawned this session and Remove spawned take it away.

## Left

- **How turning and placing feel**, in the headset: the turn's speed on the thumbstick, and whether the box and its arrow say enough of where the object goes. The object itself as the preview (`TESDataHandler::CreateReferenceAtLocation`, `TESObjectREFR::DetachHavok`) can come later, once their VR addresses are checked.
