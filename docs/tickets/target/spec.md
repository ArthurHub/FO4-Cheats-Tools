# Target

Status: needs-triage

A thing in the world as the target of actions, picked from a list of what is near. It needs no address of its own, so it comes before the ray ([pointing](../pointing/spec.md)), which adds the second way to pick.

## Done when

A reference picked from the nearby list shows in the target bar, and is killed, resurrected, unlocked, disabled and selected for the console; the player goes to it.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Nearby | Target » Nearby: the references near the player, by type and distance, to pick one from; also for what the ray cannot hit. The pick shows in the target bar | New |
| Target bar | Pinned above the page's rows: the pick's name, kind, form ID, plugin and distance or "spawned by this mod"; Nearby and Clear ([TargetBar](../../design/design-system/components/TargetBar/README.md)) | New |
| Health and mortality | Heal, damage, kill, resurrect, essential, invulnerable | New |
| Enable, disable, lock, unlock | | CT, New |
| Unlock | What is picked, or the nearest door, terminal or container; kept as a favorite in place of Cheat Terminal's potions | CT |
| Console selection | Make the pick the console's selected reference, so the mod has one selection ([ConsolePage](../../design/design-system/components/ConsolePage/README.md)) | New, PALM |
| Go to an actor or reference | Move the player to it | New |
| Remove one reference | One actor of a spawn picked and removed with the target actions, beside the front page's Remove of a whole spawn | New |

## Notes

- An action on a target acts on what is picked now ([ADR 0001](../../adr/0001-one-action-model.md)). Favorites gets a Target section, between Actors and Developer ([FavoritesPage](../../design/design-system/components/FavoritesPage/README.md)).
- A target that needs care (quest-critical, persistent, not created by the mod) shows the amber triangle and the reason; the unsafe actions are disabled ([operation classes](../../adr/0002-operation-classes.md)).
- Developer » Debug views already finds the references of the loaded cells within a range (`src/areas/developer/debugviews/NearbyReferences`).
- The pick's outline in the world, owner, activate, duplicate and delete are [reference-manipulation](../reference-manipulation/spec.md)'s.
