# Tickets

The work still to build, one feature per folder: its `spec.md`, and its issues under `issues/` once it is broken down ([conventions](../agents/issue-tracker.md), [statuses](../agents/triage-labels.md)). The author picks which ticket is built next.

A feature names its source: **CT** Cheat Terminal, **PALM** RobCo PALM (RPS UI Framework), **New** neither, or another mod studied: **FCM** [Fallout 4 Cheat Menu](https://www.nexusmods.com/fallout4/mods/110913), **F4S** [F4Settings](https://www.nexusmods.com/fallout4/mods/105617), **IDT** [In-Game Dev Tools](https://www.nexusmods.com/fallout4/mods/105619), **MX** [Modex](https://www.nexusmods.com/skyrimspecialedition/mods/137877), **PR** [Proteus](https://www.nexusmods.com/skyrimspecialedition/mods/62934), **GME** Give Me Everything, **EE** [ESP Explorer AE](https://www.nexusmods.com/fallout4/mods/102223), **FT** [Fusion Tools](https://github.com/Bryant-21/fusion-tools-fo4). What of them is not carried is [ADR 0004](../adr/0004-reference-mods-not-targets.md).

| Ticket | Holds | Blocked by |
| --- | --- | --- |
| [flat-hot-patch](flat-hot-patch/spec.md) | The entry-point hook hot patched on flat 1.10.984 and 1.11.240, as on VR and 1.10.163 | |
| [target](target/spec.md) | A thing near the player picked from a list into the target bar, and the actions on it | |
| [pointing](pointing/spec.md) | A thing picked with the ray; what spawns and where the player goes at the pointed spot | target |
| [inspect](inspect/spec.md) | The picked reference and its base record, read-only | target |
| [changing-actors](changing-actors/spec.md) | The picked actor's AI, factions, equipment and actor values; World » Toggles | target, inspect |
| [target-views](target-views/spec.md) | The debug views narrowed to the pick: an actor's skeleton | target |
| [player-extras](player-extras/spec.md) | Status effects |  |
| [weapon-armor-inspectors](weapon-armor-inspectors/spec.md) | The held weapon and a chosen armor, edited live; condition |  |
| [world-extras](world-extras/spec.md) | Reset a cell |  |
| [settings-editors](settings-editors/spec.md) | Globals, game settings, INI settings |  |
| [developer-diagnostics](developer-diagnostics/spec.md) | Snapshot, events |  |
| [debug-views-extras](debug-views-extras/spec.md) | Collision view, markers, volumes and precombined, the views on flat |  |
| [quest-internals](quest-internals/spec.md) | A quest's script variables, what starts it |  |
| [cells](cells/spec.md) | Every interior and exterior cell, to go to |  |
| [leveled-lists](leveled-lists/spec.md) | The leveled lists' entries now, script-added marked; what they give |  |
| [console-commands](console-commands/spec.md) | The console's commands offered as they are typed, with their usage, and forms for their parameters; the game's error lines in red; a command kept as a shortcut; commands in the panel's search |  |
| [missing-models](missing-models/spec.md) | The nearby references whose model is missing |  |
| [conditions](conditions/spec.md) | A form's conditions evaluated against an actor | target, for another actor |
| [placing-objects](placing-objects/spec.md) | World objects placed at the pointed spot with a preview | pointing |
| [cheats-after-load](cheats-after-load/spec.md) | God mode on again after each load |  |

## How the work is done

- Built on the [ADRs](../adr/): every feature an action of the registry, no plugin, a hook's VR address verified in the game with devbench before it is used.
- One commit at a time, reviewed and tried in the game before it is committed. A ticket ends with its spec's "Done when", checked from a script through devbench, then in the headset.
- An open question is answered in its ticket, under its spec's Open questions or in an issue; a decision it settles that is hard to reverse becomes an ADR.
- When a ticket is done, its folder is deleted; the commits keep its story.

## The test set

- Vanilla Fallout 4 VR with the DLC.
- The author's Mad God Overhaul list, for what mods add and a load order long enough to measure the lists and search.
- A save in Survival mode, a save in an interior and one in the open.
