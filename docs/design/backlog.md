# Backlog

Phase 4 of the [Mod work plan](mod-plan.md): the features with no milestone yet, by the areas of [Features](features.md). Its milestones are planned when phase 3 ends; a feature a milestone takes moves to Features with its number. The sources are those of [Features](features.md), the other mods in [Other mods](features.md#other-mods).

## Player

| Feature | What it does | Source |
| --- | --- | --- |
| Height | The player's scale: no visible change in VR ([open](open-questions.md#dll-only)) | CT |
| Fly | No clip that moves where the controller points | New |
| Status effects | Cure or give diseases, addictions and other effects | New |

## Items

| Feature | What it does | Source |
| --- | --- | --- |
| Browser filters | Non-playable items, equipment slot, legendary; plugins by load order or by name, either way | MX |
| Item preview | A card of the chosen item's stats (damage, armor rating, weight, value, mods) before adding it. No 3D model: the item spawned at the pointed spot or into the hand is the preview | FCM, MX |
| Objects | Furniture, containers, movable objects and statics, spawned in the world | New |
| Duplicate | A copy of the held or pointed item, its mods and legendary effect kept | New, EE |
| Condition | Repair the equipped items; set the health of each power armor piece | New |
| Weapon inspector | The held weapon's damage, fire rate, reload speed, recoil, spread, range, projectile, ammo and mods; edited live, which changes the base weapon until the game quits. A changed value is amber with the plugin's value beside it, and Reset puts it back | New, PR |
| Personal storage | Containers that open from the panel and empty after a question. No vanilla container can be one (each persistent one that keeps its items serves a workshop, a vendor or a quest), so it waits for a way that puts nothing of the mod's own in the save and needs no plugin ([milestone 14b](mod-plan-phase-2.md#milestone-14b-storage-dropped)) | CT |
| Armor inspector | The chosen armor's rating, resistances, weight and value; edited live, which changes the base armor until the game quits, shown as the weapon inspector's | PR |

## Actors

### Spawning

| Feature | What it does | Source |
| --- | --- | --- |
| Leveled actors | Through leveled lists | New |

### Changing actors

| Feature | What it does | Source |
| --- | --- | --- |
| Idles and animations | Play an idle or an animation on the actor, to pose a target | PR |

## World

| Feature | What it does | Source |
| --- | --- | --- |
| Reset a cell | Respawn its actors and items | New |
| Game speed | Slow motion down to a freeze, while the player moves. The engine's global time multiplier, the one VATS uses (`BSTimer::SetGlobalTimeMultiplier`, VR `0x141B96320`; the console's `sgtm`). At 0 the game's time stops while frames go on ([open](open-questions.md#game-speed): the player, ROCK and physics while slowed) | New |

## Navigation

| Feature | What it does | Source |
| --- | --- | --- |
| Test range | Targets spawned at measured distances, in a test cell or in front of the player, for weapon and lighting tests. One action, not a cell of the mod's own | SR |
| Cell browser | Every interior, and exteriors by worldspace and grid | New |
| Unstuck | Out of a wall or under the floor, to the nearest valid spot | New |

## Inspection and manipulation

| Feature | What it does | Source |
| --- | --- | --- |
| Outline | The picked reference outlined in the world, as the target bar is in the panel | New |
| Who changes it, what points to it | The plugins that change a reference; the records that point to a base record (a weapon's ammo, the recipes that make or use it): a reverse index of the load order | New, EE |
| Form browser | Every record by type, plugin and form ID; by editor ID too, for the types the game keeps ([Editor IDs](#editor-ids)) | New, EE |
| Move, rotate, scale | Grab and move it with the hand, or nudge; its size. The mod's own controls, not ROCK's held placement | New |
| Duplicate | Spawn another of its base record | New |
| Activate, owner | | New |
| Delete | After a confirmation; refused for quest and persistent references | New |
| Freeze | Stop its movement and physics | New |
| Physics and 3D | Collision, rigid bodies, velocity, mass; loaded 3D, model path, scene graph | New |
| Relationships | Linked references, enable parent | New |

### Editor IDs

Fallout 4 VR keeps an editor ID map (VR `0x59357F0`; 211,531 entries in the test load order). Checked in the game, by editor ID through the console: weapons, armor, aid, misc items, ammo, quests, perks, actor values, factions, races, keywords, weathers, globals and cells are found; NPCs are not (`WorkshopNPCMale` and `CompanionPiper` are in `Fallout4.esm` and are "not found"). So the mod finds by editor ID only those kinds, and shows an NPC by its name, form ID and plugin. The test load order has BakaFramework, which may fill part of the map: run without it before relying on a kind that is not vanilla's own.

## Quests

| Feature | What it does | Source |
| --- | --- | --- |
| Aliases | The references the quest's aliases hold | New |
| Hidden objectives | An objective the quest has not shown yet, listed and shown from its page | New |
| Form ID search elsewhere | The quest list's form ID query in the other lists: items, NPCs, map markers | New |

## Developer tools

| Feature | What it does | Source |
| --- | --- | --- |
| Snapshot | A file of the state that matters for a bug report: load order (with any plugin whose masters are missing), position, the active cheats, the target | New, IDT |
| Globals | Search by editor ID or plugin; filters for switches (0 or 1) and non-zero values; steps of 1 and 10; put one back to its value at start | F4S |
| Game settings, INI settings | Search and edit live; put one back to its value at start | New |
| Events | Watch chosen game events as they happen | New |
| Papyrus and animation | Script and animation-graph state ([open](open-questions.md#feasibility)) | New |
| Collision view | The collision shapes of what is near, drawn by CollisionVisualizerF4VR while it is installed, as a debug view; how another mod turns its drawing on is not known yet | New |
| Markers in the debug views | A Markers kind in Developer » Debug views: the editor markers (XMarker, XMarkerHeading, idle and map markers), which have no 3D of their own, drawn at their place with their heading | New |
| Debug views on flat | The world views and the damage at the hit on flat Fallout 4: CommonFramework's debug draw carried to flat's draw host | New |

## Shared capabilities

| Feature | What it does | Source |
| --- | --- | --- |
| Sharing | Bookmarks are a file, exported and imported | New |
| A view's actions in the area list | A page drawn by its own view (World » Weather) names the actions it holds, so a held weather puts the amber dot and count on its area, and On now's help line says where it lives ("On World » Weather."). Today the panel finds an action only among a page's rows | New |

## Integrations and extensibility

| Feature | What it does | Source |
| --- | --- | --- |
| ROCK | An item added straight into the hand. Equipping stays the Pip-Boy's: the browser only adds | New |
| Extension API | Other mods register actions and switches in the [registry](features.md#actions) the mod's own features use: each gets a row, is listed on the front page while on, and goes off with Reset. Such as FRIK's skeleton view and ROCK's grab zones. Reached the same way as Mods Config FO4 VR's native API, so a mod author learns one pattern. Built last: until then, a mod's debug toggle is a setting in Mods Config FO4 VR | New |
