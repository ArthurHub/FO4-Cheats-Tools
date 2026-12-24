# Target

Status: ready-for-agent

A thing in the world as the target of actions, picked from a list of what is near. It needs no address of its own, so it comes before the ray ([pointing](../pointing/spec.md)), which adds the second way to pick.

## Done when

A reference picked from the nearby list shows in the target bar, and is killed, resurrected, unlocked, disabled and selected for the console; the player goes to it.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Nearby | Target » Nearby: the references near the player, by type and distance, to pick one from; also for what the ray cannot hit. The pick shows in the target bar | New |
| Target bar | Pinned above the page's rows: the pick's name, kind, form ID, plugin and distance or "spawned by this mod"; Nearby and Clear ([TargetBar](../../design/design-system/components/TargetBar/README.md)) | New |
| Outline | The pick outlined in `accent` in the world, as the target bar is in the panel, so the two name the same thing: a box round its bounds first, VR only | New, FT |
| Health and mortality | Heal, damage, kill, resurrect, essential, invulnerable | New |
| Enable, disable, lock, unlock | | CT, New |
| Activate | The pick activated as the player would activate it, as the console's `activate` | New |
| Owner | The pick's owner set or cleared, for tests of stealing and ownership | New |
| Delete | After a confirmation; refused for quest and persistent references | New |
| Unlock | What is picked, or the nearest door, terminal or container; kept as a favorite in place of Cheat Terminal's potions | CT |
| Console selection | Make the pick the console's selected reference, so the mod has one selection ([ConsolePage](../../design/design-system/components/ConsolePage/README.md)) | New, PALM |
| Go to an actor or reference | Move the player to it | New |
| Remove one reference | One actor of a spawn picked and removed with the target actions, beside the front page's Remove of a whole spawn | New |

## Notes

- An action on a target acts on what is picked now ([ADR 0001](../../adr/0001-one-action-model.md)). Favorites gets a Target section, between Actors and Developer ([FavoritesPage](../../design/design-system/components/FavoritesPage/README.md)).
- A target that needs care (quest-critical, persistent, not created by the mod) shows the amber triangle and the reason; the unsafe actions are disabled ([operation classes](../../adr/0002-operation-classes.md)).
- Developer » Debug views already finds the references of the loaded cells within a range (the framework's `game::findReferencesNear`, `core/game/Places.h`).
- **The outline is a box first:** the framework's debug draw round the pick's bounds, as Debug views draws one (`drawReference` in `DebugViewsActions.cpp`), seen through walls. It needs no address. It is VR only, and not drawn while the debug overlay is off (`bDebugDrawEnabled` or its binding), where the target bar alone names the pick.
- **A true contour later:** the engine's VATS highlight, as ROCK uses it on VR (`VatsSelectionHighlight.cpp`), in any color; it needs addresses and shares its state with VATS and ROCK. Not an effect shader: it takes a form's color, not `accent`.
- **Console selection** is a feature of its own, not the outline.
- **The console's tint:** the game tints the console's selected reference in `iConsoleSelectedRefColor:Menu`. Fusion Tools writes it (`0x1F000000` with the HUD's color, about 12% alpha), then clears the selection and selects the reference again, as the game tints only when the pick changes, and puts the setting back when its highlight is turned off. With the target the console's selection, this is an outline with no hook; whether VR draws the tint in the headset is checked in the game first.
