# Features

Every feature of the mod, by capability area. The areas work together: a weapon found in the item browser, a place, an actor pointed at and a cheat can all be favorites, and a cheat is turned off by a reset.

Each feature has its source, and its milestone in the [Mod work plan](mod-plan.md), with ✓ once built. What has no milestone yet, phase 4, is in the [Backlog](backlog.md). The sources:

- **CT**: Cheat Terminal has it; how this mod handles each of its menus is in [Cheat Terminal parity](cheat-terminal.md).
- **PALM**: RobCo PALM (RPS UI Framework) has it; see [PALM parity](palm.md).
- **New**: neither has it.
- Other mods that have it, studied in November 2026 ([Other mods](#other-mods)): **FCM** Fallout 4 Cheat Menu, **F4S** F4Settings, **IDT** In-Game Dev Tools, **MX** Modex, **PR** Proteus, **GME** Give Me Everything, **SR** Sandbox Room, **EE** ESP Explorer AE.

## Actions

Every operation of the mod is an action: registered once, with an id, its parameters, its [class](#operation-classes) and a result that says what it did. A row of the panel runs an action, and so does everything else:

- Favorites keep actions with their parameters, and run them again; the front page keeps the last action, with Rerun.
- devbench runs them, from the first milestone: a script or an agent drives a test in a running game and reads each result.
- Other mods register their own in the same registry ([extension API](backlog.md#integrations-and-extensibility)).

A favorite is what saves an action: one action with its parameters. There are no saved lists of actions: a test's whole setup is kept as a [named save](#testing-sessions).

An action on a target (kill, freeze AI, inspect) does not keep its target: run from Favorites or by Rerun, it acts on what is picked now, and is disabled while nothing is picked.

## Operation classes

Not every operation has the same consequences. Each action has a class, which decides how the panel treats it.

| Class | Examples | How the mod treats it |
| --- | --- | --- |
| Read-only | Inspect a reference, read actor values | Nothing changes |
| Temporary | God mode, AI frozen, a debug view; an override (a held weather, a frozen time of day) | Listed on the front page while on; Reset turns it off, and an override is released: the game chooses its own again |
| Persistent | Add items, add a perk, complete or fail a quest objective; every value (movement speed, carry weight, timescale, difficulty, the level) | Part of the save from then on; Reset does not undo it. A value is set back by hand, its default in the help line: if the player set it, they want it |
| Destructive | Delete a reference, set a quest stage, start, stop, complete or reset a quest, load or delete a checkpoint, remove every item | Asks for a confirmation that says what cannot be undone, but where the action runs at once from its red row (load a checkpoint, remove every item). It makes no save: a checkpoint made beforehand is the way back |

- The class follows where the change lives. A cheat the DLL holds on (a flag, [the hook](#how-the-cheats-work)) is temporary: a load starts without it. A value written to an actor value or a global is persistent, and the game saves it. It outlives the session, so the help line shows the game's default for its row where one is known (timescale 20): the cue that a value was left changed, and the number to set it back to. A game setting set as a value (jump height) is not saved by the game: the mod puts back the game's value when a save loads, with no Reset of its own.
- What the mod tracks (the cheats that are on, the game settings it changed, the spawn registry) lasts for the session: until a save loads or the game quits. The mod writes nothing of its own to the save.
- Loading a save turns the cheats off and empties what was tracked. A checkpoint loaded from the panel keeps the cheats and debug views on: the player asked for that load. A spawn that was saved with the game is the game's own after the load: Remove spawned no longer acts on it.
- The way back from a test, and the way to repeat it, is a named save made from the panel: [Checkpoints](#testing-sessions).
- Extra care, and a refusal where it is unsafe: references the mod did not create, quest-critical actors, persistent references, unloaded objects, and edits to a base record, which change every copy.

## Player

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| God mode | No damage, infinite AP and ammo, as the console's god mode | CT | 4 ✓ |
| Immortality | Takes damage, never dies | CT | 4 ✓ |
| Health, AP, radiation | Set; restore all three and the crippled limbs | CT, New | 4 ✓ |
| No radiation | Radiation never builds up | FCM | 4 ✓ |
| No survival needs | No hunger, thirst or sleep in Survival, the needs the player has cured as it turns on | FCM | 14a ✓ |
| Ammo | Infinite ammo, grenades and mines; no reload, the magazine in hand filled again as it is fired | CT, FCM | 4 ✓ |
| Infinite AP | Action points refilled while on, outside god mode | CT, FCM | 4 ✓ |
| Carry weight | More by an amount; infinite | CT, FCM | 4 ✓ |
| Fall damage | None | FCM | 4 ✓ |
| Combat cheats | One-shot kill, always critical, no spread (flat: a VR player's shots take no cone of fire), no sway (flat: in VR the player's hands are the sway), longer chems (a chem's duration ×5 to ×100, kept in the config) | CT | 11 ✓ |
| VATS cheats | Perfect VATS, more stored criticals (4 to 9999, kept in the config) | CT | 11 ✓ |
| Power armor cheats | Infinite fusion core, power armor never breaks | CT | 11 ✓ |
| Weapon cheats | No recoil, rapid fire (guns), automatic, on the held weapon | CT | 11 ✓ |
| Stealth and locks | Perfect stealth, easy lockpicking (a broken pick's lock tried again too), instantly unlocked terminals (a terminal opens to its menu at any level) | CT | 11 ✓ |
| Item cheats | Infinite items, always legendary drops (an enemy spawned while on) | CT, New | 11 ✓ |
| Travel | No time passes on fast travel | CT | 14a ✓ |
| Movement | Movement speed, animation speed, jump height | CT, FCM | 4 ✓ |
| SPECIAL | Each stat, to 99 or capped at 11 by a setting (on by default) | CT | 4 ✓ |
| XP and level | Add perk points or XP; raise the level, the game's level-up with its perk points | CT, New | 4 ✓ |
| Perks | The perk chart from the game data with a rank slider per perk, a switch for a perk of one rank; companion perks | CT | 4 ✓ |
| Chances | Pacify chance, Mysterious Stranger chance | CT | 14a ✓ |
| No clip | Walk through everything | PALM | 4 ✓ |
| Actor values | Every actor value, a slider each | New | 18 |

### How the cheats work

The mod is a DLL with no plugin, so no cheat is a perk. A cheat is on while the DLL holds it on: nothing is added to the save, and a load starts with it off. Movement and more carry weight by an amount are not cheats in this sense: they are [persistent](#operation-classes) values, which the game saves. A game setting is not saved: one the mod changes, a cheat's (infinite carry weight, no fall damage) or a value's (jump height), is put back to the game's value when a save loads.

A flag the game has shows the game's state whoever set it: one the console turned on is listed on the front page too, and Reset and a load turn it off. Each change is made in the game directly, its address checked with devbench, rather than through a console command. The cheats work in a Survival save; the engine ignores the god mode and immortality flags there, so in VR the mod also holds the VR settings that force them (`bForceGodMode:VR`, `bForceImmortal:VR`); flat has no such setting, so there they do not hold in Survival. A game setting is the same for every actor, so NPCs and companions get its cheat too.

| Route | Cheats |
| --- | --- |
| A flag the game has | God mode, immortality, no clip |
| A game setting held while the cheat is on, the game's value put back when it is off and at a load | Infinite carry weight (`fAVDCarryWeightBase`), no fall damage (`fJumpFallHeightMin`), no time on fast travel (`fFastTravelSpeedMult`, which a fast travel's time divides by: held high, a fast travel passes none) |
| One hook on the function that evaluates every perk entry point, `BGSEntryPoint::HandleEntryPoint`: while a cheat is on, the hook writes over the result of its entry points, or multiplies it (a chem's duration) | Always critical, longer chems, easy lockpicking, no sway (flat), no spread (flat), one-shot kill, perfect stealth, perfect VATS, more stored VATS criticals |
| The held weapon's data, changed again on each equip and load, and put back before a save and changed again after it: the instance's own data, else the weapon record's, which every copy shares while it is changed | Rapid fire (a gun's fire rate ×2), automatic; on flat, no recoil through a copy of the weapon's aim model with no recoil, given to the instance alone, as the aim model is a form many weapons share |
| A VR game setting held while the cheat is on, put back when it is off and at a load | No recoil in VR (`bUseRecoil:VR` and `bUseKickback:VR` at 0, tried in the headset; ROCK forces both on, and its help line says so) |
| Logic of the DLL's own, where Cheat Terminal runs a quest script | Infinite ammo, grenades and items; infinite AP and no reload, refilled each frame; infinite fusion core; always legendary drops; instantly unlocked terminals (the player activating a locked terminal heard through `TESActivateEvent`, which the game sends before the terminal checks its lock and the hacking skill, so it is unlocked there and opens to its menu, at any level; the unlock the game's to keep) |
| Vanilla globals held while the cheat is on, put back when it is off, at a load and before a save | No survival needs (`HC_Rule_SustenanceEffects`, `HC_Rule_SleepEffects` at 0: the Survival manager's rules for hunger, thirst and sleep), always legendary drops (`ChanceLegendary`, `LL_EpicChance_Standard`, `LL_EpicChance_VendorBase`, `LL_EpicChance_Armor_Boss`, `LL_ChanceNone_PowerArmorMod`, as Cheat Terminal's perk fragment sets them) |
| A vanilla global the game reads, set as a [persistent](#operation-classes) value | Pacify chance (`holdupPacifyChanceGlobal`, 40 by default), Mysterious Stranger chance (`VATSStrangerOdds`, 0.10) |
| A vanilla keyword the engine checks, on the player while the cheat is on, taken off before a save and put back after it | Power armor never breaks (`PowerArmorPreventArmorDamageKeyword`) |

The hook is one detour on `BGSEntryPoint::HandleEntryPoint` (address library ID 714336, VR `0x14054b7e0`, status 4), with each cheat's entry points taken from Cheat Terminal's perks. The function is variadic and called very often: the detour forwards arguments it cannot count, and must cost nothing while no cheat is on. Checked in the game: no other mod of the test load order hooks it, and its first 15 bytes are four plain instructions (`mov rax, rsp`, then the arguments stored to the shadow space) with no RIP-relative operand, so an entry detour copies them as they are. The detour takes a fixed number of arguments, more than any entry point passes, and forwards them all to the original unchanged: on x64 the caller owns the stack, so the slots past the real arguments are read and passed on harmlessly. While no cheat of it is on, it tests one flag and calls the original; with one on, it calls the original, then writes the result through the pointer at the entry point's argument count, taken from the engine's own table of entry points. Each entry point has its own arguments, so where its result lives is checked per cheat, in the game with devbench. Found in the game: the engine keeps each entry point's filter argument count, value type and result count in static tables, which the hook reads from the function's own instructions in VR and flat 1.10.163, 1.10.984 and 1.11.240 (the same code in each); the function leaves the result alone where the owner has no perk for the entry point, so the cheat's value is what stays. An entry point the game reads as it equips a weapon and keeps, as the aim model's cone of fire (`kModConeOfFireMult`), changes only at the next equip: its cheat equips the held weapon again as it is turned on or off. Flat Fallout 4 has it too (ID 2206243, 714336 on 1.10.163).

Cheat Terminal's script features that this mod carries run through vanilla forms and vanilla scripts, never Cheat Terminal's own: the Survival rules are the vanilla `HC_Rule_*` globals, cell respawn `HC_HoursToRespawnCellMult` and `HC_HoursToRespawnCellClearedMult`, and allowing Survival again the game's "Survival Denied" stat; build size and happiness are actor values on the workshop reference (`WorkshopMaxTriangles`, `WorkshopMaxDraws`, `WorkshopRatingHappiness`...); settlers are added to and taken out of a workshop, and repair is done, through the vanilla `WorkshopParentScript`; unlocks are vanilla globals (`PA_Global_Material_*`, the paint jobs) and a quest stage; affinity is the `CA_Affinity` actor value with the Followers quest's `SendAffinityEvent` and the companions' vanilla "Loves" events. A vanilla script function is called from the DLL, as FO4-CommonLib allows on VR; where Papyrus only wraps an engine function (a native), the DLL calls the engine function through FO4-CommonLib instead, added there at its VR address.

## Items

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Item browser | Every item of the load order by plugin (in load order) and type, with search; All plugins with the Ammo type is every round | PALM | 3 ✓ |
| Item groups | Groups under a type, from the game's keywords so a mod's items join: weapon kinds, apparel, armor families, power armor, chems, food, drinks, components, magazines, bobbleheads. Cheat Terminal's curated misc groups (toys, vases, ...) are not carried | CT | 3 ✓ |
| Obtainable weapons and armor only | A config option, on by default, and a switch in the browser's Options for the session: only the weapons and armor the player can get in normal play, from a leveled list, a container, an NPC or a recipe. Other types are all listed, as most keys, magazines and bobbleheads are placed in the world | New | 3 ✓ |
| Item subgroups | Subgroups under a group, from the game data so a mod's items join: apparel and armor by biped slots, guns by their keywords, melee by its hands, explosives in grenades and mines. Sections of the list, not entries of the Type list. Cheat Terminal's curated apparel groups (factions, pre-war, wasteland) are not carried: no data marks them | CT | 3 ✓ |
| Add to inventory | Any amount, on round stops or typed exactly; a weapon with its ammo | CT, PALM | 3 ✓ |
| Bulk adds | Every crafting component, every key, caps, every magazine, every vanilla bobblehead with its effect (picked up from the world, as Cheat Terminal does); ammo for the held weapon and for every weapon carried | CT, New | 3 ✓ |
| Item kits | Named sets of items added in one go from Items » Kits, kept in `ItemKits.toml` so a mod's items join, in the sections the file names: shipped with a survival kit, the common weapons, chems, explosives, armor sets and the unique weapons | New | 3 ✓ |
| Mods and legendary effects | The mods that fit the held, worn or chosen item, attached at once or added loose, and the item equipped from the same page; legendary effects the same way, the one attached removed. A kit's item names its mods, added with them attached: a kit per weapon with each of its scopes, for testing scopes | CT | 9 ✓ |
| Remove | Every item but the Pip-Boy and quest items (after a confirmation), or chosen items | CT, New | 3 ✓ |
| Spawn in the world | At the pointed spot | New | 16 |
| Power armor, ready to wear | A frame with a full set and a fusion core, placed in front of the player from Items » Power armor, and listed on the front page with Remove; at the pointed spot with milestone 16 | GME | 9 ✓ |

## Actors

NPCs, creatures, companions and factions. An action on an actor acts on the one pointed at, or a chosen one.

### Spawning

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Spawn an NPC | Any NPC of the load order, by plugin and type, a curated list of the mod's own first (`CommonNpcs.toml`), with a count; a unique NPC is a copy, tagged | CT | 6 ✓ |
| Where | In front of the player, in rows of five facing the player | CT | 6 ✓ |
| Where, pointed | At the pointed spot, or beside the pointed actor | New | 16 |
| Disposition | Ally (fights the player's enemies, does not follow), default (as the record has it) or foe (hostile and aggressive), on the spawned reference only; a unique NPC as its record has it | CT | 6 ✓ |
| Companion | A spawned or pointed actor as a teammate or a companion, if the game allows it without a quest of the mod ([open](open-questions.md#dll-only)) | CT | 18 |
| State | Normal, frozen, passive, invulnerable | New | 18 |

### Changing actors

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Reputation | The player's standing with Cheat Terminal's 22 factions | CT | 14a ✓ |
| Health and mortality | Heal, damage, kill, resurrect, essential, invulnerable | New | 15 |
| AI and combat | Enable, disable or freeze AI; start or stop combat; pacify | New | 18 |
| Any faction | Relations and membership for any faction of the load order | New | 18 |
| Equipment | Inspect, add, remove, equip | New | 18 |
| Actor values and behavior | Actor values; aggression, confidence, assistance | New | 18 |
| Scale | Size | CT, New | 18 |
| Summon and go to | Bring the actor to the player, or the player to it | CT, New | 18 |

### Companions and vendors

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Teleport companions | Each vanilla and DLC companion comes to the player, or the player goes to it; the list as data, `Companions.toml` | CT | 14e ✓ |
| Companion cheats | Infinite ammo, infinite carry weight, power armor never breaks, held on the companion they were turned on for, taken off before a save. No essential: the Followers quest's alias makes a companion essential | CT | 14e ✓ |
| Companion affinity | The next affinity dialogue unlocked. A companion's SPECIAL, height and speed are the actor page's, for any actor (milestone 18) | CT | 14e ✓ |
| Hostile companion | A companion hostile to the player tagged so, and made friendly: the enmity of its own crime faction (`CompanionCrimeFaction_<name>`, which the player's hits make an enemy) cleared, its combat and alarm ended and its anger at the player's hits cleared, as Papyrus `StopCombatAlarm` does; its crime faction shown; one still hostile is so by its relationship or another faction, which Player » Reputation sets | New | 14e ✓ |
| Teleport vendors | Cheat Terminal's named vendors, the list as data, `Vendors.toml`, by place: the player goes to a vendor, to its editor place where its reference is not in memory, and brings one whose reference is | CT | 14e ✓ |

## World

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Date and time | Time of day, day, month and year, each a row as any value; freeze the time of day | CT, New | 7 ✓ |
| Timescale | A slider over round stops (1 real time, 20 the default, up to 500) | CT | 7 ✓ |
| Weather | Every weather of the load order, folding by kind (clear, rain, fog, storm, cloudy), the current one shown: set; holding it and blending in are switches. Turning Hold off releases a held weather to the game's own | CT, F4S | 7 ✓ |
| Difficulty and damage | The difficulty; incoming and outgoing damage multipliers, the difficulty's game settings, put back at a load | CT, New | 7 ✓ |
| World toggles | AI, combat AI, detection, grass and the like, with their state shown | New | 18 |
| Clear the area | Kill, pacify or resurrect every actor near the player | New | 18 |

### Survival

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Survival rules | Fast travel, stimpaks heal limbs, companions heal, encumbrance effects: settings of the config, written to the vanilla `HC_Rule_*` globals at every load of a Survival save | CT | 14c ✓ |
| Cell respawn | Days to respawn a cell, and a cleared cell, over stops that hold both modes' defaults, through the vanilla multipliers | CT | 14c ✓ |
| Allow Survival again | A save that left Survival offers it again in the game's difficulty menu: the game's "Survival Denied" stat lowered, as Cheat Terminal does | CT | 14c ✓ |

### Workshops

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Spawn settlers and workbenches | Cheat Terminal's 10 settler types and the DLC's (Far Harbor, Vault-Tec, Nuka-World's raiders), 5 workbenches and the trade caravan post, in front of the player in the settlement they are in, a settler assigned to it and a workbench part of it; a workbench outside a settlement too, gone as its cell unloads; at the pointed spot with milestone 16 | CT | 14d ✓ |
| Workshop actions | Build size halved or doubled, happiness to 100, repair, every component by an amount, at the settlement the player is in; every workshop unlock, anywhere | CT | 14d ✓ |

## Navigation

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Map markers | Every map marker of the load order by worldspace, with search and a filter (enabled, discovered, visited); a marker discovered, or visited for fast travel, by its own button. Go moves the player, in Survival too | CT | 5 ✓ |
| Test cells | Cheat Terminal's debug cells and five of the DLC's. Left by a Go to a map marker or a bookmark, or by loading a save | CT | 5 ✓ |
| Bookmarks | Named places with their cell or worldspace, position and facing, kept across saves; names unique; one whose plugin is not loaded is disabled | CT | 5 ✓ |
| Teleport to the pointed spot | A blink to where the ray hits | New | 16 |
| Go to an actor or reference | Move the player to it | New | 15 |

## Inspection and manipulation

A **base record** is the definition of a thing (the Combat Rifle), used to find, spawn and read a definition. A **reference** is one instance in the world (that Combat Rifle on that table), used to read and change its state.

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Nearby | A list of the references near the player, by type and distance, to pick one from; also for what the ray cannot hit. The pick shows in the target bar | New | 15 |
| Pick | The ray picks a reference | New | 16 |
| Inspect a reference | Name, reference and base form IDs, the plugin that defines it, cell, position, rotation, type, keywords, flags, enabled, destroyed, locked, owner | New | 17 |
| Inspect a base record | Form ID, plugin, name, type, key stats, keywords, model | New, EE | 17 |
| Inspect an actor | Actor values, factions, perks, inventory, equipment, AI package, combat target | New | 18 |
| Console selection | Make it the console's selected reference | New | 15 |
| Enable, disable, lock, unlock | | CT, New | 15 |
| Unlock | What is picked, or the nearest door, terminal or container | CT | 15 |

## Quests

Setting a stage runs the quest's scripts; their side effects cannot be undone by setting the stage back.

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Quest browser | Find quests by name, editor ID or form ID, by plugin and type, listed by status (World » Quests), the running ones the Pip-Boy lists apart from those it does not, the Pip-Boy's quests and no control quests unless Options says otherwise, a radiant quest named as the game fills it; each opens a page of its own with its status and stage, objectives and stages (those with a log entry, unless Logged stages only is off); set a stage from the quest's own stages, after a question; move to its target. Replaces Cheat Terminal's quest fixes | New | 13 ✓ |
| Quest lifecycle | Start, stop, complete or reset a quest, each after a question (destructive); complete or fail an objective of a running quest, at once (persistent) | New | 13 ✓ |

## Developer tools

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Console | Everything the console prints; a command line on the framework keyboard or the real one, with history | PALM | 2 ✓ |
| Console shortcuts | Rows from `ConsoleShortcuts.toml`, each running its commands in order | PALM | 2 ✓ |
| Damage readout | Damage dealt and taken, as it happens, from the hit data the hit event carries (`TESHitEvent`: health, total, physical and resisted damage, blocked share, limb, critical, sneak), which Fallout 4 VR fills for every hit on an actor: a hit the player deals shows its damage where it lands, for 4 seconds (VR; its size and seconds in the config), a shot's pellets as one hit; every hit, dealt and taken, is listed on Developer » Damage | IDT | 12 ✓ |
| Debug views | Bounds (a box from the object bounds), axes and names of the references near the player, of the kinds picked and within a range (Developer » Debug views), the nearest 200, drawn through walls with CommonFramework's debug draw; VR only | New | 12 ✓ |
| Views on the target | The picked actor's skeleton and bones; the damage readout narrowed to the hits on the target | New | 19 |

## Testing sessions

The mod knows what it created and what it changed in this session, so a test can be cleaned up. A named save keeps a test's start, so the test can be repeated.

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Spawn registry | Every reference the mod spawned in this session, with its base record, where it was placed and how; on the front page, a row per spawn | New | 6 ✓ |
| Remove spawned | Remove one spawn from the front page, or every one with devbench; one reference with the target actions (15) | New | 6 ✓ |
| Reset | Every temporary change off: the cheats, the overrides released ([classes](#operation-classes)) | New | 8 ✓ |
| Checkpoints | Named saves made from the panel (Save here, on Developer » Checkpoints and the front page), listed newest first for the character loaded and loaded from the panel: the way back from what Reset does not undo. A test is set up by hand once and saved; loading the save starts it again, and is its cleanup, with what is on and the game settings the mod sets kept on. Named as typed, the place where left empty, never written over; each listed with when it was saved, beside Delete, which asks first, and Load; in a Survival save too | New | 10 ✓ |

Examples of a test set up once and kept as a checkpoint, from the author's own mods:

- **Weapons** (ROCK, True Scopes): a weapon equipped, ammo, god mode, a target with its AI off, damage shown.
- **Combat**: a test cell, a loadout, five hostile raiders and two friendly settlers, the difficulty set.
- **Lighting** (Immersive Flashlight): a bookmark, midnight, clear weather, the time of day frozen, objects at known distances.
- **Body and interaction** (FRIK, ROCK): a weapon and an outfit equipped, objects to handle, hostile AI off, the skeleton shown.

The cheats and debug views of a setup are not in its save. A checkpoint loaded from the panel keeps on the ones that are on; after the game was quit, they are turned on again from Favorites.

## Shared capabilities

They apply across every area, as one system each, and each runs the [actions](#actions) of the registry.

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Favorites | Any action with its parameters, kept to run again: a weapon to add, a spawn, a weather, a place, a cheat, a perk at a rank. A value, a destructive action or a Remove is no favorite. By area, in the area list's order; the actions on a target under Target. Kept in the mod's own file, `Favorites.toml` under `Mods_Config`, each form by plugin name and local form ID, so a load-order change keeps them | New | 8 ✓ |
| Search | The panel's one search, the area list's header, as Mods Config FO4 VR's. It finds every row's name and every list's entries (items, NPCs, map markers, perks, weathers, quests): the area list keeps the pages with a match, each with how many. Pages have no search field of their own. A list joins the search when its page's milestone ships | New, MX | 1
| Last action | The last action with its parameters, on the front page, with Rerun and its result in the help line: the last run, from a row, a favorite or devbench, of an action that is not a switch, a value, a Remove or a destructive action, whatever its result. Only the last one is kept: favorites are for actions to keep | New | 8 ✓ |
| Missing content | A favorite or bookmark whose plugin or record is missing is disabled and says which | New | 5 ✓, 8 ✓ |
| Localization | Every string the panel shows goes through one lookup, the framework's, so a translation file translates the panel, its quick launch entry and its Mods Config page without touching the pages: `Interface\Translations\CheatsToolsFO4VR_<language>.txt` (`CheatsToolsFO4_` on flat), in Mods Config FO4 VR's menu language and again as the player picks another. The release ships the English as the translators' template ([translating.md](../translating.md)). The file format and the fonts are Mods Config FO4 VR's. Names from the game data come from the game, in its own language | FCM, MX | 1 ✓, translation files ✓ |

## Integrations and extensibility

| Feature | What it does | Source | Milestone |
| --- | --- | --- | --- |
| Mods Config FO4 VR | The mod's settings as a config spec page, and its quick launch entry and the page's Open button, the only ways to open the panel in VR: pressing either closes Mods Config and opens the panel. On flat the config's open key opens and closes it too, and its minimize key minimizes and restores it | New | 1 ✓ |
| devbench | The mod's actions as a devbench tool: list them, run one with its parameters, read its result. An agent or a script sets up a test in a running game and checks it | New | 1 ✓ |

## Other mods

Studied on 26 November 2026, from their Nexus pages (or search excerpts where the page did not load), for features this list lacked; ESP Explorer AE on 29 November, from the reference library's analysis of its source.

| Mod | Game | What it adds to this list | Not taken |
| --- | --- | --- | --- |
| [Fallout 4 Cheat Menu](https://www.nexusmods.com/fallout4/mods/110913) (FCM) | Fallout 4, F4SE | No radiation; no hunger, thirst or sleep; an item preview with stats; 11 languages | The preview's 3D model; a master switch that leaves cheats on |
| [F4Settings](https://www.nexusmods.com/fallout4/mods/105617) (F4S) | Fallout 4, F4SE, PrismaUI | Globals with filters and quick steps; weather grouped by kind | Teleport to workshops: Map markers has every settlement's marker |
| [In-Game Dev Tools](https://www.nexusmods.com/fallout4/mods/105619) (IDT) | Fallout 4, F4SE, PrismaUI | The damage readout; missing masters in the snapshot | Load-order conflict scanning: previs, record overrides, leveled lists, scripts, navmesh ([not goals](README.md#not-goals)) |
| [Modex](https://www.nexusmods.com/skyrimspecialedition/mods/137877) (MX) | Skyrim SE, SKSE | Browser filters, the item preview | The blacklist; kits; multi-select |
| [Proteus](https://www.nexusmods.com/skyrimspecialedition/mods/62934) (PR) | Skyrim SE | Idles, armor and weapon edits | Outfits copied between actors; renaming an item; control of an actor; edits kept as files; character save and switch, its death system, spell edits |
| Give Me Everything (GME) | Fallout 4 | Power armor ready to wear | |
| Sandbox Room (SR) | Fallout 4, plugin | A target range | A cell of its own, which needs a plugin |
| [ESP Explorer AE](https://www.nexusmods.com/fallout4/mods/102223) (EE) | Fallout 4 1.11, F4SE, Dear ImGui | A duplicate that keeps the item's mods and legendary effect; the records that point to a base record | Comparing two records; collections and saved views; a query syntax (`plugin:`, `type:`, `damage>`); the F4SE log viewer; the loaded archives list |
| [Cheat Terminal](https://www.nexusmods.com/fallout4/mods/13285) | Fallout 4, holotape | Covered in [Cheat Terminal parity](cheat-terminal.md) | |
