# Conditions

Status: needs-triage
Blocked by: [target](../target/spec.md), for an actor other than the player

A form's conditions evaluated now, against an actor: which line holds and which does not.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Conditions | A form's conditions, each line with its function, parameters, comparison and value, true or false now; the OR groups shown, and the whole | FT |
| Which forms | The actor's AI package now; a perk of the player and its entry points; an active magic effect; a quest's | FT |

## Notes

- **Why:** "why does my perk not fire", "why does the NPC not run my package": the answer is a condition that is false now. The Creation Kit and xEdit show the conditions, not their value in the game; the console tests one function at a time, typed.
- **Where:** on the player first, which needs no target; Target » Actor once [target](../target/spec.md) and [changing-actors](../changing-actors/spec.md) are built.
- **How:** each line through `TESConditionItem::IsTrue` with the subject and target references, combined in OR groups by each line's flag, as the game combines them. Fusion Tools' Actor Lab evaluates the conditions of packages, idles, perks, magic effects and quests so, at most 1024 lines, and skips the functions that need an alias or a package's parameter, which the evaluation lacks.
- **Shared:** a line's function is named from the game's script functions, which Developer » Console's command table reads ([ConsolePage](../../design/design-system/components/ConsolePage/README.md)).
- **Class:** read-only.
- **Cost:** medium to large: each form type's condition lists, and the subject and target each needs.

## Open questions

- `TESConditionItem::IsTrue` has no VR tag in FO4-CommonLib: checked in the game before use.
- A perk entry point's conditions have several tabs (the perk's owner, the weapon, the target): which reference fills each here?
- The lines that need context the evaluation lacks (an alias, a package's parameter): shown as not evaluated, with why.
