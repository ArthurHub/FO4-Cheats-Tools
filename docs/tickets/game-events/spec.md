# Game events

Status: needs-triage

Developer » Events: chosen game events as they happen.

## What it holds

| Feature | What it does | Source |
| --- | --- | --- |
| Events | Watch chosen game events as they happen | New, FT |

## Notes

- **Events:** a page where chosen game events (a hit, an activation, combat started, a death, a cell loaded, a menu opened, an item equipped) arrive as a live list with their details, for a modder asking whether the game fires one and in what order. Each kind is a sink on its engine event source and a line of its own details, some with a VR address checked first. Developer » Damage already watches one, the hits, and is the pattern. devbench's events are not these: they carry what mods emit of their own state, not the game's events.
- **Events in Fusion Tools:** its Actor Lab records one actor's events (the animation events it sends and receives, the graph's variables changed, its hits with the damage and what was resisted), at most 2000, cleared at a load; its loading timeline keeps the last 200 of the player positioned, a cell attached or detached, a cell fully loaded. Both are kinds worth taking: one actor's (the [target](../target/spec.md), once there is one) and the cell's, for a mod whose cell or actor does not come up as it should.

## Open questions

- What do the event sources cost while watched? FO4-CommonLib has them with their VR addresses (`RE/Bethesda/Events.h`): kills, combat, cells fully loaded, locks, doors opened and closed, packages, quest stages, starts and stops, scenes, items equipped among them; deaths, containers and sneaking are not tested on VR yet.
- Which kinds come first?
