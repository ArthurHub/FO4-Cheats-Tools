# Quest page extras

Status: needs-triage

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Aliases | The references the quest's aliases hold | New |

## Notes

- A section of a quest's page (World » Quests » a quest), which its design lists as not there yet ([QuestPage](../../design/design-system/components/QuestPage/README.md)).
- **Aliases:** a quest's named slots (the companion, the target, the item to fetch, the location), filled with references as it starts. Each listed by name with the reference it holds now (name, form ID, plugin) or empty. A stuck quest is often an alias that did not fill or holds the wrong reference, which the console does not show at a look. Once the [target](../target/spec.md) ticket is built, an alias's reference can be picked as the target.
- **Cost:** small, on the page that exists: the aliases and the address check below.

## Open questions

- FO4-CommonLib's `TESQuest::GetAliasedRef` uses ID 847223, which the address library's database names `DoGetAliasedRef(uint)` (VR `0x5DE170`); `GetAliasedRef(uint)` is 688914 (VR `0x5C7A20`). Which one does the function mean? Actors » Companions already reads the Followers quest's aliases through it (`CompanionActions.cpp`) and works in the game; checked before an alias of any quest is listed.
