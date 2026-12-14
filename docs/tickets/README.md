# Tickets

The work still to build, one feature per folder: its `spec.md`, and its issues under `issues/` once it is broken down ([conventions](../agents/issue-tracker.md), [statuses](../agents/triage-labels.md)).

A feature names its source: **CT** Cheat Terminal, **PALM** RobCo PALM (RPS UI Framework), **New** neither, or another mod studied: **FCM** [Fallout 4 Cheat Menu](https://www.nexusmods.com/fallout4/mods/110913), **F4S** [F4Settings](https://www.nexusmods.com/fallout4/mods/105617), **IDT** [In-Game Dev Tools](https://www.nexusmods.com/fallout4/mods/105619), **MX** [Modex](https://www.nexusmods.com/skyrimspecialedition/mods/137877), **PR** [Proteus](https://www.nexusmods.com/skyrimspecialedition/mods/62934), **GME** Give Me Everything, **EE** [ESP Explorer AE](https://www.nexusmods.com/fallout4/mods/102223), **FT** [Fusion Tools](https://github.com/Bryant-21/fusion-tools-fo4). What of them is not carried is [ADR 0004](../adr/0004-reference-mods-not-targets.md).

## Fixes

| Ticket | Done when | Blocked by |
| --- | --- | --- |
| [flat-hot-patch](flat-hot-patch/spec.md) | On flat 1.10.984 and 1.11.240 the entry-point hook goes in at its first use as a hot patch, through the int3 run 0x69 bytes before the function | |

## Phase 3

Inspection and manipulation: a thing in the world as the target of actions, picked from a list of what is near, then with the ray.

| Ticket | Done when | Blocked by |
| --- | --- | --- |
| [target](target/spec.md) | A reference picked from the nearby list shows in the target bar, and is killed, resurrected, unlocked, disabled and selected for the console; the player goes to it | |
| [pointing](pointing/spec.md) | A reference is picked with the ray; an item and an NPC spawn at the pointed spot; the player teleports there | target |
| [inspect](inspect/spec.md) | A picked reference and its base record are inspected: form IDs, the plugins that define and change it, cell, position, rotation, keywords, flags, lock and owner | target |
| [changing-actors](changing-actors/spec.md) | A picked actor's AI is frozen, its faction changed, its equipment and actor values edited | target, inspect |
| [target-views](target-views/spec.md) | A picked actor's skeleton is drawn in the world | target |

## Backlog

Not planned yet: a ticket gets its "done when" when it is picked up.

| Ticket | Holds | Blocked by |
| --- | --- | --- |
| [player-extras](player-extras/spec.md) | Status effects |  |
| [weapon-armor-inspectors](weapon-armor-inspectors/spec.md) | The held weapon and a chosen armor, edited live; condition |  |
| [world-extras](world-extras/spec.md) | Reset a cell |  |
| [settings-editors](settings-editors/spec.md) | Globals, game settings, INI settings |  |
| [developer-diagnostics](developer-diagnostics/spec.md) | Snapshot, events |  |
| [debug-views-extras](debug-views-extras/spec.md) | Collision view, markers, volumes and precombined, the views on flat |  |
| [quest-internals](quest-internals/spec.md) | A quest's script variables, what starts it |  |
| [cells](cells/spec.md) | Every interior and exterior cell, to go to |  |
| [leveled-lists](leveled-lists/spec.md) | The leveled lists' entries now, script-added marked; what they give |  |
| [console-commands](console-commands/spec.md) | The game's commands listed; completion |  |
| [missing-models](missing-models/spec.md) | The nearby references whose model is missing |  |
| [conditions](conditions/spec.md) | A form's conditions evaluated against an actor | target, for another actor |
| [placing-objects](placing-objects/spec.md) | World objects placed at the pointed spot with a preview | pointing |
| [cheats-after-load](cheats-after-load/spec.md) | God mode on again after each load |  |
| [research](research/spec.md) | Engine questions no feature owns, one issue each |  |

## How the work is done

- Built on the [ADRs](../adr/): every feature an action of the registry, no plugin, a hook's VR address verified in the game with devbench before it is used.
- One commit at a time, reviewed and tried in the game before it is committed. A ticket ends with its "done when", checked from a script through devbench, then in the headset.
- An open question is answered in its ticket, a spec's Open questions or an issue of [research](research/spec.md); a decision it settles that is hard to reverse becomes an ADR.
- When a ticket is done, its folder is deleted; the commits keep its story.

## The test set

- Vanilla Fallout 4 VR with the DLC.
- The author's Mad God Overhaul list, for what mods add and a load order long enough to measure the lists and search.
- A save in Survival mode, a save in an interior and one in the open.
