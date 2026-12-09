# Mod work plan

The milestones that build the mod, in order. When to release is decided separately, not by this plan.

- **Phase 1, core:** the action model, the console, the item browser, the main cheats, teleporting, NPCs, time and weather, and the workflow that makes a test repeatable.
- **Phase 2, sandbox:** mods and legendary effects, checkpoints, the entry-point cheats and debug views; then the quest browser and what is carried of the rest of Cheat Terminal.
- **Phase 3, inspection and manipulation:** a thing in the world as the target of actions: picked from a list of what is near, then with the ray; acted on, inspected, spawned at and teleported to; an actor changed; the debug views on it.
- **Phase 4, developer toolkit:** the [Backlog](backlog.md): the developer tools, the extension API and what the milestones of phases 2 and 3 did not take. Its milestones are planned when phase 3 ends.

[Cheat Terminal parity](cheat-terminal.md) is a reference of what Cheat Terminal has, not a gate: a feature of it comes when its milestone does.

## How the work is done

- One commit at a time, reviewed and tried in the game before it is committed. Each milestone ends with its "done when", tried in the headset.
- A milestone's commits are planned when it starts, in `mod-plan-phase-<n>.md` ([phase 1](mod-plan-phase-1.md), [phase 2](mod-plan-phase-2.md)). Numbering: mod commits `M`, framework commits `F`. A new commit takes the next free number; a commit keeps its number when it moves to another milestone.
- Every feature is built as [actions](features.md#actions) of the registry, from the first one: the panel's rows, favorites, Rerun and devbench run the same action.
- devbench runs any action from milestone 1 on, so a milestone's "done when" is checked from a script before it is tried in the headset.
- Game-free code (the action registry, the item index, search, the spawn registry, favorites, value rules) is unit tested, linking the framework and CommonLibF4 with `REL::NO_GAME`.
- A commit that settles an [open question](open-questions.md) updates the design docs.
- A cheat is built the way the game allows without a plugin ([How the cheats work](features.md#how-the-cheats-work)). One that needs a hook gets its VR address verified in the game, with devbench, before it is used.
- Status is `todo`, `in review` or `done`.

## The test set

- Vanilla Fallout 4 VR with the DLC, for every list Cheat Terminal has (items, NPCs, map markers, test cells).
- The author's Mad God Overhaul list, for what mods add: items, NPCs, weather, map markers, perks, and a load order long enough to measure the item index and search.
- A save in Survival mode, a save in an interior and one in the open, for the cheats and teleports that depend on them.

## Milestones

### Phase 1: Core

| # | Milestone | Done when | Status |
| --- | --- | --- | --- |
| 1 | Foundation | The panel opens from Mods Config FO4 VR's quick launch, shows the area pages and a help line; an action runs from a row and from devbench, and says what it did; the mod's settings are edited in Mods Config FO4 VR | done |
| 2 | Console | A command typed on the framework keyboard runs and its output shows; a shortcut from `ConsoleShortcuts.toml` runs its commands | done |
| 3 | Item browser | An item of a mod's plugin is found by plugin, type and search, and added in any amount; a weapon comes with its ammo; Remove every item asks first and offers Save first | done |
| 4 | Player | God mode, immortality, infinite ammo, more carry weight, no clip, movement, SPECIAL, XP, level and perks are changed from the panel, and each shows the game's value | done |
| 5 | Teleport | The player moves to a map marker found by search, to a test cell, and to a bookmark made in another cell, and out of a test cell by a map marker | done |
| 6 | NPCs | A group of a mod's NPCs is spawned beside the player as allies or foes, and a spawn's Remove removes them and nothing else | done |
| 7 | World | The date, time, timescale, weather and difficulty are set and shown | done |
| 8 | Workflow | A favorite item, place and cheat each run from Favorites; the last spawn runs again from the front page; the front page lists the cheats and overrides that are on, each turned off by its own row | done |

What each milestone holds:

1. **Foundation.** The F4SE plugin on CommonFramework. The panel, its pages, navigation and the help line, on CommonFramework's controls, with the shell copied from Mods Config FO4 VR's where the framework lacks it ([Mods Config FO4 VR](README.md#mods-config-fo4-vr)). Opening from the mod's [quick launch entry](README.md#mods-config-fo4-vr) in Mods Config, which closes Mods Config. The [search](features.md#shared-capabilities) in the area list, over the pages' rows; each later list (items, map markers, NPCs, perks, weathers) joins it in its own milestone. The [action registry](features.md#actions): an action's id, parameters, class and result, with the [class](features.md#operation-classes) deciding the front page's list, Reset and the confirmation. One lookup for every string the panel shows. The mod's config file and its config spec page in Mods Config. The devbench tool, last: it lists the actions, runs one with its parameters and returns its result. The panel's look comes from the design system, designed before this milestone.
2. **Console.** The console's output, the command line on the framework keyboard or the real one, its history, the status line and the shortcuts of `ConsoleShortcuts.toml`, as [PALM's Console](palm.md#console). The console capture is the framework's, its address CommonLibF4VR's. It comes second because it reaches what the later milestones have not built yet.
3. **Item browser.** The Spawner's index (plugins in load order, types), the groups the game's keywords mark, search, Add with an amount, a weapon with its ammo, every component, every key, caps, every magazine and bobblehead, ammo for the carried weapons, item kits, Remove. Remove every item is the first destructive action, so the confirmation and Save first are built here. The index and search measured on the long load order.
4. **Player.** The cheats the game has a flag for (god mode, immortality, no clip), no radiation, the ones the DLL refills (infinite ammo, no reload, infinite AP) and the ones that hold a game setting (infinite carry weight, no fall damage). The values: health, AP and radiation, more carry weight, movement and animation speed, jump height (a game setting, put back at a load) and height, each with the game's default in its help line and no Reset: a value the player set stays. SPECIAL, XP, perk points and level, the perk chart folding by SPECIAL with a rank slider per perk.
5. **Teleport.** Map markers of the load order by worldspace with search, show and enable all; Cheat Terminal's test cells; bookmarks kept across saves.
6. **NPCs.** Every NPC of the load order with search, a curated list of the mod's own first; a count and a disposition; spawned beside the player. The spawn registry for the session, each spawn with Remove.
7. **World.** The date and time as rows, freezing the time of day, the timescale, every weather of the load order (set, hold, release), the difficulty.
8. **Workflow.** Favorites of every kind, the last action with Rerun, and each override's Release on the front page. Each is a view of the action registry, so none needs a change to the features built before it.

### Phase 2: Sandbox

| # | Milestone | Done when | Status |
| --- | --- | --- | --- |
| 9 | Mods and legendary | A mod of the load order is attached to the held weapon, a legendary effect added; a power armor set is placed ready to enter | done |
| 10 | Checkpoints | A test set up by hand is saved under a name from the panel; loading it from the panel starts the test again, with its cheats, overrides and game settings still on; no action offers Save first | done |
| 11 | Entry-point cheats | The cheats milestone 11 adds to Player » Cheats turn on and off, the page in four sections with Common first, each listed on the front page while on; one-shot kill, always critical, no spread (flat), no sway, perfect VATS, more stored criticals, longer chems, perfect stealth, easy lockpicking and no limit on placed mines through one hook that costs nothing while they are off ([open](open-questions.md#dll-only)) | todo |
| 12 | Debug views | The bounds, axes and names of nearby references are drawn in the world, each a switch listed on the front page while on; the damage of each hit shows as it happens | todo |
| 13 | Quest browser | A quest found by name shows its stage and objectives, a stage is set from its own stages, and the player moves to its target | todo |
| 14a | Cheat Terminal's remainder: Player | No survival needs and no time on fast travel turn on and off, the chances are set, and the 22 factions' relations are set, as [Cheat Terminal parity](cheat-terminal.md) has them | todo |
| 14b | Storage | The eight personal storage containers open from the panel, and are emptied after a question | todo |
| 14c | Survival | The game's save and autosave, the Survival rules, cell respawn, and Survival mode turned on again if its route is found | todo |
| 14d | Workshops | Settlers and workbenches placed, and the workshop actions on this workshop or every one | todo |
| 14e | Companions and vendors | Every companion and vendor brought or gone to; the companion's cheats and its next affinity talk | todo |

- Milestone 11 starts with the hook and perfect stealth alone, tried in the headset. If the hook does not hold, the cheats that need it are not carried, and the milestone keeps the others.
- Milestones 14a to 14e hold only what general features carry; they are one milestone split in five, so phase 3 keeps its numbers. What Cheat Terminal does with one script per action (the DLC's own actions, the quest and companion fixes, custom companions, workshop clean-up) is not built. The Survival rules, affinity and the workshop actions run through vanilla forms and scripts ([How the cheats work](features.md#how-the-cheats-work)); how it re-enables Survival is checked first ([open](open-questions.md#dll-only)).
- What phase 2 places in the world (power armor, settlers, workbenches) goes in front of the player; the pointed spot comes with milestone 16.

### Phase 3: Inspection and manipulation

| # | Milestone | Done when | Status |
| --- | --- | --- | --- |
| 15 | Target | A reference picked from the nearby list shows in the target bar, and is killed, resurrected, unlocked, disabled and selected for the console; the player goes to it | todo |
| 16 | Pointing | A reference is picked with the ray; an item and an NPC spawn at the pointed spot; the player teleports there | todo |
| 17 | Inspect | A picked reference and its base record are inspected: form IDs, plugin, cell, position, rotation, keywords, flags, lock and owner | todo |
| 18 | Changing actors | A picked actor's AI is frozen, its faction changed, its equipment and actor values edited | todo |
| 19 | Views on the target | A picked actor's skeleton is drawn in the world, and the damage of each hit on the target shows as it happens | todo |

- The target comes before the ray: milestone 15 builds the target bar and the actions on a thing over the nearby list, which needs no address of its own. Milestone 16 adds the ray, the one part whose VR address is checked in the game first, and with it the pointed spot.
- Left to the backlog: the pick's outline in the world (the target bar names it), owner, activate, duplicate and delete, and which plugins change a reference and which records point to a base record.

What each milestone of phases 2 and 3 holds is the Milestone column of [Features](features.md); its "done when" is a sample of it. Phase 4 is the [Backlog](backlog.md).

### Phase 4: Developer toolkit

Planned when phase 3 ends, from the [Backlog](backlog.md): the weapon and armor inspectors, the form, cell and globals browsers, moving references, game and INI settings, events, the snapshot, sharing bookmarks, and the extension API last.
