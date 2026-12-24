# Snapshot

Status: ready-for-agent

Developer: a file of the state that matters for a bug report, written by one press.

## Done when

One press writes the file, with the load order, any plugin whose master is missing, the place, and the cheats and settings the mod has on; the result says where it is.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Snapshot | A file of the state that matters for a bug report: load order (with any plugin whose masters are missing), position, the active cheats, the target | New, IDT, FT |

## Notes

- **Snapshot:** one press writes a text file in the mod's config folder, for the player to attach to a bug report: the load order, a plugin whose masters are missing named (a common cause of broken records and crashes); the cell or worldspace and the position; what the mod has on (the active cheats, the held settings, what it spawned), so another mod's author sees the bug came with god mode on or a weather held; and the target, once there is one. The mod holds most of it already (the session tracker's On now, the plugins by name, the player's cell). It serves a bug that leaves the game running, not a crash. Fusion Tools' export adds the cell's loading state and the last loading events, which [game-events](../game-events/spec.md)' cell kinds would give here.
