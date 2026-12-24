# Target

Status: ready-for-human

Built: a thing near the player picked from Target » Nearby into the target bar, and the actions on it.

## Left

- **The outline's look**, in the headset: the box round the pick's bounds in `accent`, seen through walls (VR only).

## Later

- **A true contour:** the engine's VATS highlight, as ROCK uses it on VR (`VatsSelectionHighlight.cpp`), in any color; it needs addresses and shares its state with VATS and ROCK. Not an effect shader: it takes a form's color, not `accent`.
- **The console's tint:** the game tints the console's selected reference in `iConsoleSelectedRefColor:Menu`. Fusion Tools writes it (`0x1F000000` with the HUD's color, about 12% alpha), then clears the selection and selects the reference again, as the game tints only when the pick changes, and puts the setting back when its highlight is turned off. With the target the console's selection, this is an outline with no hook; whether VR draws the tint in the headset is checked in the game first.
