# The framework's input hooks at first use

Type: task
Status: done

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

## Done

The suppressor's `update`, each frame on the game thread, installs the vtable hook at the first frame an owner hides something, and retries a failed install only while one does; it reads the left controller's index only once installed. `suppress` itself calls no OpenVR, so the framework's linked tests, which have no `openvr_api.dll`, still run it. The hook stays, through a close and a load. In this mod the owner is the panel's pointer, so the hook goes in at the frame after its ray first reaches the panel. The framework's input README and CHANGELOG say so.

Tried in the VR game (`CT-idle-test`), in two fresh launches: after the launch and load, no install line in the log, and a trigger press fired the 10mm pistol in hand. The panel opened with the ray on it: the install line in the next frame, and a trigger press ran the row under the ray (No clip) while the pistol did not fire; the panel closed, the same press fired. Reopened, and again after a load: the trigger suppressed, no second install line.

Not changed: the controllers', haptics' and VR UI's updates each frame (about 0.01 ms together). The controllers' poll and the haptics' two controller index reads run whether the mod uses them or not; making them lazy is another framework change, for every mod on it, and was left out of this issue.
