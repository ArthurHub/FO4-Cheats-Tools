# Tickets

The work still to build, one feature per folder: its `spec.md`, and its issues under `issues/` once it is broken down ([conventions](../agents/issue-tracker.md), [statuses](../agents/triage-labels.md)). The author picks which ticket is built next; the order below is the one agreed.

A feature names its source: **CT** Cheat Terminal, **PALM** RobCo PALM (RPS UI Framework), **New** neither, or another mod studied: **FCM** [Fallout 4 Cheat Menu](https://www.nexusmods.com/fallout4/mods/110913), **F4S** [F4Settings](https://www.nexusmods.com/fallout4/mods/105617), **IDT** [In-Game Dev Tools](https://www.nexusmods.com/fallout4/mods/105619), **MX** [Modex](https://www.nexusmods.com/skyrimspecialedition/mods/137877), **PR** [Proteus](https://www.nexusmods.com/skyrimspecialedition/mods/62934), **GME** Give Me Everything, **EE** [ESP Explorer AE](https://www.nexusmods.com/fallout4/mods/102223), **FT** [Fusion Tools](https://github.com/Bryant-21/fusion-tools-fo4). What of them is not carried is [ADR 0004](../adr/0004-reference-mods-not-targets.md).

In the order to build. **Checked** is where its "Done when" is seen: what devbench answers needs no one in the headset, so it comes first while there is no one to try it there. The submodules' move to `Libxse-commonlib-sync`, once all its commits are pushed, comes before the next ticket.

### Buildable now, checked through devbench

| Ticket | Holds | Blocked by | Checked |
| --- | --- | --- | --- |
| [script-added-items](script-added-items/spec.md) | The item browser's obtainable items, with what scripts add to the leveled lists |  | devbench |
| [target](target/spec.md) | A thing near the player picked from a list into the target bar, and the actions on it |  | devbench; the outline in the headset |
| [inspect](inspect/spec.md) | The picked reference and its base record, read-only | target | devbench |
| [settings-editors](settings-editors/spec.md) | Globals and game settings, edited; INI settings, read |  | devbench |
| [leveled-lists](leveled-lists/spec.md) | The leveled lists' entries now, script-added marked; what they give |  | devbench |
| [quest-internals](quest-internals/spec.md) | A quest's script variables, what starts it | `Libxse-commonlib-sync`, for what starts it | devbench |
| [weapon-armor-inspectors](weapon-armor-inspectors/spec.md) | The held weapon, then a chosen armor, edited live |  | devbench; the feel in the headset |
| [snapshot](snapshot/spec.md) | A file of the state that matters for a bug report |  | devbench |
| [world-toggles](world-toggles/spec.md) | AI, detection, grass and the like switched; clearing the area |  | devbench |
| [player-actor-values](player-actor-values/spec.md) | Every actor value of the player |  | devbench |
| [cells](cells/spec.md) | Every interior and exterior cell, to go to |  | devbench |
| [player-extras](player-extras/spec.md) | Addictions and diseases cured by one button |  | devbench |

### Needs the headset

| Ticket | Holds | Blocked by | Checked |
| --- | --- | --- | --- |
| [pointing](pointing/spec.md) | A thing picked with the ray; what spawns and where the player goes at the pointed spot | target | headset |
| [markers-and-volumes](markers-and-volumes/spec.md) | Editor markers, trigger volumes and precombined references, drawn in the world |  | headset |
| [target-views](target-views/spec.md) | The debug views narrowed to the pick: an actor's skeleton | target | headset |
| [placing-objects](placing-objects/spec.md) | World objects placed at the pointed spot with a preview | pointing | headset |

### Waits for `Libxse-commonlib-sync`

| Ticket | Holds | Blocked by | Checked |
| --- | --- | --- | --- |
| [flat-hot-patch](flat-hot-patch/spec.md) | The entry-point hook hot patched on flat 1.10.984 and 1.11.240, as on VR and 1.10.163 | `Libxse-commonlib-sync` | devbench, on a flat game |
| [conditions](conditions/spec.md) | A form's conditions evaluated against an actor | `Libxse-commonlib-sync`; target, for another actor | devbench |
| [changing-actors](changing-actors/spec.md) | The picked actor's AI, factions, equipment and actor values, as a teammate | target, inspect; `Libxse-commonlib-sync`, for the teammate | devbench |
| [missing-models](missing-models/spec.md) | The nearby references whose model is missing | `Libxse-commonlib-sync` | devbench; the marks in the headset |
| [game-events](game-events/spec.md) | Chosen game events as they happen | `Libxse-commonlib-sync` | devbench |
| [collision-view](collision-view/spec.md) | The collision shapes of what is near, drawn by the mod itself | `Libxse-commonlib-sync` | headset |

## How the work is done

- Built on the [ADRs](../adr/): every feature an action of the registry, no plugin, a hook's VR address verified in the game with devbench before it is used.
- One commit at a time, reviewed and tried in the game before it is committed. A ticket ends with its spec's "Done when", checked from a script through devbench, then in the headset.
- A ticket whose devbench checks pass with only the headset left stays, its status `ready-for-human` and what to try in the headset under "Left".
- An open question is answered in its ticket, under its spec's Open questions or in an issue; a decision it settles that is hard to reverse becomes an ADR.
- When a ticket is done, its folder is deleted; the commits keep its story.

## The test set

- Vanilla Fallout 4 VR with the DLC.
- The author's Mad God Overhaul list, for what mods add and a load order long enough to measure the lists and search.
- A save in Survival mode, a save in an interior and one in the open.
