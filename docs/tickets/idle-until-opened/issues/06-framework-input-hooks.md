# The framework's input hooks at first use

Type: task
Status: ready-for-agent

In FO4-CommonFramework, not this mod, but in its DLL and every mod's on the framework:

- VR: `VRControllersSuppressor::update` patches `IVRSystem`'s vtable (`GetControllerState`, `GetControllerStateWithPose`) at the first frame (`src/vr/input/VRControllersSuppressor.cpp`), whether the mod ever suppresses input or not. Every controller read of the game goes through it from then on. The log has it at game load: "IVRSystem vtable hook installed (slots 34/35)".
- Flat: `GameInput::install` hooks the input receivers' processing (`MenuControls`, `PlayerControls`, `PlayerCamera`) at game load (`src/flat/game/GameInput.cpp`). Flat's open key reads it, so it is what opening needs on flat.
- Every frame: the controllers, haptics and VR UI updated, about 0.01 ms in devbench's perf.

## Fix

- The suppressor patches the vtable the first time an owner suppresses or inverts something (the panel's pointer as it opens), not at the first frame. The vtable patch is one pointer store each, safe during play (`patchVtableSlot` already handles a poll that reaches the hook as it is written).
- Flat's `GameInput` stays at game load: the open key needs it.

A framework commit and the submodule bump. It changes every mod on the framework, Mods Config FO4 VR's included, so it lands last, as its own framework commit.

## Check

VR: a session with the panel never opened has no vtable hook in the log. The panel opened: its pointer suppresses the trigger, as now.
