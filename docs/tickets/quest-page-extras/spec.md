# Quest page extras

Status: needs-triage

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Aliases | The references the quest's aliases hold | New |
| Hidden objectives | An objective the quest has not shown yet, listed and shown from its page | New |

## Notes

- Both are sections of a quest's page (World » Quests » a quest), which its design lists as not there yet ([QuestPage](../../design/design-system/components/QuestPage/README.md)).
- **Aliases:** a quest's named slots (the companion, the target, the item to fetch, the location), filled with references as it starts. Each listed by name with the reference it holds now (name, form ID, plugin) or empty. A stuck quest is often an alias that did not fill or holds the wrong reference, which the console does not show at a look. Once the [target](../target/spec.md) ticket is built, an alias's reference can be picked as the target.
- **Hidden objectives:** the objectives the quest has not displayed, listed after the shown ones and marked so, each with **Show**, as the console's `setobjectivedisplayed`: for a quest stuck on an objective that never appeared, or a quest mod's later objectives tried without playing up to them. Persistent, as Fail and Complete on an objective: it changes the save, and Reset does not take it back.
- **Cost:** small, on the page and actions that exist: the objectives not displayed and one action; the aliases and the address check below.

## Open questions

- FO4-CommonLib's `TESQuest::GetAliasedRef` uses ID 847223, which the address library's database names `DoGetAliasedRef(uint)` (VR `0x5DE170`); `GetAliasedRef(uint)` is 688914 (VR `0x5C7A20`). Which one does the function mean? Actors » Companions already reads the Followers quest's aliases through it (`CompanionActions.cpp`) and works in the game; checked before an alias of any quest is listed.
