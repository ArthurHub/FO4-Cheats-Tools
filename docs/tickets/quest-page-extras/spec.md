# Quest page extras

Status: needs-triage

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Aliases | The references the quest's aliases hold | New |
| Hidden objectives | An objective the quest has not shown yet, listed and shown from its page | New |

## Open questions

- FO4-CommonLib's `TESQuest::GetAliasedRef` uses ID 847223, which the address library's database names `DoGetAliasedRef(uint)` (VR `0x5DE170`); `GetAliasedRef(uint)` is 688914 (VR `0x5C7A20`). Which one does the function mean? Actors » Companions already reads the Followers quest's aliases through it (`CompanionActions.cpp`) and works in the game; checked before an alias of any quest is listed.
