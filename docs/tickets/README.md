# Tickets

The work still to build, one feature per folder: its `spec.md`, and its issues under `issues/` once it is broken down ([conventions](../agents/issue-tracker.md), [statuses](../agents/triage-labels.md)). The author picks which ticket is built next; the order below is the one agreed.

A feature names its source: **CT** Cheat Terminal, **PALM** RobCo PALM (RPS UI Framework), **New** neither, or another mod studied: **FCM** [Fallout 4 Cheat Menu](https://www.nexusmods.com/fallout4/mods/110913), **F4S** [F4Settings](https://www.nexusmods.com/fallout4/mods/105617), **IDT** [In-Game Dev Tools](https://www.nexusmods.com/fallout4/mods/105619), **MX** [Modex](https://www.nexusmods.com/skyrimspecialedition/mods/137877), **PR** [Proteus](https://www.nexusmods.com/skyrimspecialedition/mods/62934), **GME** Give Me Everything, **EE** [ESP Explorer AE](https://www.nexusmods.com/fallout4/mods/102223), **FT** [Fusion Tools](https://github.com/Bryant-21/fusion-tools-fo4). What of them is not carried is [ADR 0004](../adr/0004-reference-mods-not-targets.md).

In the order to build. Everything is built and checked through devbench, which also poses the hands, points and presses. **Left at the end** is what only the author's eye in the headset settles: how a thing looks or feels. It holds up no ticket after it.

| Ticket | Holds | Blocked by | Left at the end |
| --- | --- | --- | --- |
| [target](target/spec.md) | Built: only its look in the headset is left |  | The outline's look |
| [weapon-armor-inspectors](weapon-armor-inspectors/spec.md) | Built: only a changed weapon's feel in the headset is left |  | How a changed weapon feels |
| [pointing](pointing/spec.md) | Built: only its feel in the headset is left |  | How aiming feels |
| [markers-and-volumes](markers-and-volumes/spec.md) | Built: only its look in the headset is left |  | The marks' look |
| [target-views](target-views/spec.md) | Built: only its look in the headset is left |  | The skeleton's look |
| [placing-objects](placing-objects/spec.md) | Built: only its feel in the headset is left |  | How turning and placing feel |
| [changing-actors](changing-actors/spec.md) | Built but for one actor's AI on and off | `Actor::SetProcessMe` in FO4-CommonLib |  |
| [missing-models](missing-models/spec.md) | Built: only its look in the headset is left |  | The marks' look |
| [collision-view](collision-view/spec.md) | Built: only its look in the headset is left |  | The shapes' look; the frame rate in the headset |
| [cheats-back-on](cheats-back-on/spec.md) | The front page offers to turn on again the cheats a load turned off |  |  |
| [target-scripts](target-scripts/spec.md) | Target » Inspect: the scripts on the picked reference, with their variables and properties now |  |  |
| [effects-and-spells](effects-and-spells/spec.md) | The effects on the player or the target, and any spell given, cast or taken away | End alone: a dispel in FO4-CommonLib |  |
| [what-changed](what-changed/spec.md) | Developer: a mark, then what differs since: values, globals, perks, items, quests |  |  |
| [animations-and-sounds](animations-and-sounds/spec.md) | Any idle played on the target, any sound heard |  |  |

## How the work is done

- Built on the [ADRs](../adr/): every feature an action of the registry, no plugin, a hook's VR address verified in the game with devbench before it is used.
- One commit at a time, tried in the game before it is committed. A ticket ends with its spec's "Done when", checked through devbench.
- What is left for the headset, a look or a feel, goes in the ticket under "Left", its status `ready-for-human`, and the work goes on with the next one.
- An open question is answered in its ticket, under its spec's Open questions or in an issue; a decision it settles that is hard to reverse becomes an ADR.
- When a ticket is done, its folder is deleted; the commits keep its story.

## The test set

- Vanilla Fallout 4 VR with the DLC.
- The author's Mad God Overhaul list, for what mods add and a load order long enough to measure the lists and search.
- A save in Survival mode, a save in an interior and one in the open.
