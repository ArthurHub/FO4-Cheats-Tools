# TESDataHandler runtime data on VR

Type: research
Status: needs-triage

Where is `TESDataHandler`'s runtime data on VR? FO4-CommonLib's `GetRuntimeData()` returns `0xFF0`, inside `loadedMods`, where the VR struct has it at `0x17C0`. The mod does not read it today; checked before it does.
