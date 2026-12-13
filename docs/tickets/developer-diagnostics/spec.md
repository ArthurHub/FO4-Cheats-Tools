# Developer diagnostics

Status: needs-triage

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Snapshot | A file of the state that matters for a bug report: load order (with any plugin whose masters are missing), position, the active cheats, the target | New, IDT |
| Events | Watch chosen game events as they happen | New |

## Notes

- **Snapshot:** one press writes a text file in the mod's config folder, for the player to attach to a bug report: the load order, a plugin whose masters are missing named (a common cause of broken records and crashes); the cell or worldspace and the position; what the mod has on (the active cheats, the held settings, what it spawned), so another mod's author sees the bug came with god mode on or a weather held; and the target, once there is one. The mod holds most of it already (the session tracker's On now, the plugins by name, the player's cell). It serves a bug that leaves the game running, not a crash.
- **Events:** a page where chosen game events (a hit, an activation, combat started, a death, a cell loaded, a menu opened, an item equipped) arrive as a live list with their details, for a modder asking whether the game fires one and in what order. Each kind is a sink on its engine event source and a line of its own details, some with a VR address checked first. Developer » Damage already watches one, the hits, and is the pattern. devbench's events are not these: they carry what mods emit of their own state, not the game's events.

## Open questions

- Which game event sources does Fallout 4 VR expose, at which addresses, and what do they cost while watched?
