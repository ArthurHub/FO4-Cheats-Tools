# Conditions

Status: ready-for-agent

Built: a form's conditions evaluated now, line by line, of the player's AI package, the effects active on them, a perk's ranks and a quest (Developer » Conditions and a quest's page, [ConditionsPage](../../design/design-system/components/ConditionsPage/README.md)). What is not built is a perk's entry points, after the other tickets.

## Done when

The conditions of a perk's entry points show under its ranks', the owner's tab evaluated on the player, the others with why they are not.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Perk entry points | A perk's entry points' conditions, by tab | New |

## Notes

- **Why:** "why does my perk not fire": a perk's rank can be had and its entry point still not run, by a condition that is false now.
- **What exists:** `checkConditions` of the framework's `core/game/Conditions.h`, given a scope (subject, target, owner, event), and `ConditionForms`, which reads an owner's lists.

## Decided

- **The owner's tab on the player, the others not evaluated;** then the target from the pick and the weapon from the hand.

## To verify first

- The layout of a perk's entry in FO4-CommonLib, and how the game gives a condition a weapon's form.
