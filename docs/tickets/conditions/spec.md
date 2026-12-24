# Conditions

Status: ready-for-agent
Blocked by: [target](../target/spec.md), for an actor other than the player

## Done when

The conditions of the player's AI package, a perk, an active magic effect and a quest show, line by line, true, false or not evaluated with why, and the whole.

A form's conditions evaluated now, against an actor: which line holds and which does not.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Conditions | A form's conditions, each line with its function, parameters, comparison and value, true or false now; the OR groups shown, and the whole | FT |
| Which forms | The actor's AI package now; whether a perk can be taken; an active magic effect; a quest's | FT |
| Perk entry points | A perk's entry points' conditions, by tab; after the others | New |

## Notes

- **Why:** "why does my perk not fire", "why does the NPC not run my package": the answer is a condition that is false now. The Creation Kit and xEdit show the conditions, not their value in the game; the console tests one function at a time, typed.
- **Where:** on the player first, which needs no target; Target » Actor once [target](../target/spec.md) and [changing-actors](../changing-actors/spec.md) are built.
- **How:** each line through `TESConditionItem::IsTrue` with the subject and target references, combined in OR groups by each line's flag, as the game combines them. Fusion Tools' Actor Lab evaluates the conditions of packages, idles, perks, magic effects and quests so, at most 1024 lines, and skips the functions that need an alias or a package's parameter, which the evaluation lacks.
- **Shared:** a line's function is named from the game's script functions, which Developer » Console's command table reads ([ConsolePage](../../design/design-system/components/ConsolePage/README.md)).
- **Class:** read-only.
- **Cost:** medium to large: each form type's condition lists, and the subject and target each needs.

## Decided

- **Packages, a perk's own conditions, magic effects and quests first.** Perk entry points after: Fusion Tools does not evaluate them, and what the game passes for each tab is not known.
- **A line that needs what the evaluation lacks** (an alias, a package's parameter, an event) shows as not evaluated, with why, and its group as unknown unless another line decides it, as in Fusion Tools.
- **Entry points, when they come:** the owner's tab on the player, the others not evaluated; then the target from the pick and the weapon from the hand.

## To verify first

- What `ConditionCheckParams::InitFromForm` fills in for a quest or a package: with it, lines that need an alias or a package's parameter may be evaluated after all. `TESConditionItem::IsTrue(ConditionCheckParams&)` is tested on VR, the one that takes two references is not.
- For entry points: the layout of a perk's entry in FO4-CommonLib, and how the game gives a condition a weapon's form.
