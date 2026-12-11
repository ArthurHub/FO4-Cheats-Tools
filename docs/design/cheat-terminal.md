# Cheat Terminal parity

Every menu of Cheat Terminal and how this mod handles it, read from the menu tree of `CheatTerminal.esp` (gir489 build) in Modding-Reference: 1653 terminal pages, 13 218 menu entries. The order of the sections is the terminal's top menu. A count in brackets is the number of entries the terminal has there.

A reference, not a gate: a feature of Cheat Terminal comes when its milestone of the [Mod work plan](mod-plan.md) does. The features themselves, with what this mod adds, are in [Features](features.md):

| Cheat Terminal menu | Area in Features |
| --- | --- |
| SPECIALs and Perks, Cheats, Player manipulation | [Player](features.md#player) |
| Items and Equipment, Personal Storage, Item manipulation | [Items](features.md#items) |
| Spawn NPC, Companion manipulation, Reputation, Teleport merchants | [Actors](features.md#actors) |
| World manipulation, Survival manipulation, Workshop manipulation | [World](features.md#world) |
| Move to Location, Map markers, Position | [Navigation](features.md#navigation) |
| Unlock nearest | [Inspection and manipulation](features.md#inspection-and-manipulation) |
| Quests | [Quests](features.md#quests) |

- **As in CT**: the same effect.
- **Improved**: the same effect through a better control, from the load order instead of a fixed list, or the VR-native way.
- **Replaced**: the need is met another way, named in the row.
- **Not carried**: left out, with the reason. Cheat Terminal runs in VR, so a player who wants such a feature keeps Cheat Terminal installed. This mod ignores Cheat Terminal's perks: the front page and Reset cover only this mod's own changes.

## How Cheat Terminal works

One ESP and Papyrus, no DLL: it hooks nothing, which is why it runs unchanged in VR. Its parts, from `F4VR/Analysis/silver/Cheat-Terminal_*` in Modding-Reference:

- A toggled cheat is one of 22 perks the menu adds and removes. Most are perk entry points (no spread is `kModConeOfFireMult` 0); god mode, infinite ammo, grenades and items also start a quest whose script does work every tick, and fast travel time a quest whose script saves the calendar as the Pip-Boy opens and writes it back as the player teleports. The entry point of each cheat is in `Cheat-Terminal_RE_REFERENCE.md`.
- A one-shot action is a magic effect cast on the player, whose script does it.
- A setting is one of 139 globals, which perk conditions read for magnitudes.
- DLC and mod sections show when a detection global set at start says the plugin is loaded.
- In Survival it sets `bEnableConsoleMenuDuringSurvival` and re-applies toggles on each load.

This mod is a DLL only. A row that rests on one of Cheat Terminal's forms says how it works without it, and the cheats' routes are in [How the cheats work](features.md#how-the-cheats-work). What Cheat Terminal does with one script per action (the quest fixes, the DLC's own actions, the companion fixes) is not carried: each would have to be written again from its decompiled script.

## SPECIALs and Perks

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| SPECIAL [161] | Each of the 7: set to 1, 5, 10, 50 or 99 (50 and 99 only with the SPECIAL cap off), +1, −1, and the current value | Improved: a stepper per stat showing the value, 1 to 99, or to 11 while the SPECIAL cap setting is on |
| Perks [327] | Each vanilla perk of the 7 trees: add rank 1 to max, or remove | Improved: the perk chart from the game data, each perk with a rank stepper from 0 to its max, so DLC and mod perks show |
| Companion perks [26] | Enable or disable each companion's perk (Trigger Rush, Robot Sympathy, Combat Medic, ...) | As in CT, from the game's companion perks |
| Far Harbor, Nuka-World, Fallout London perks | Their own menus under Downloadable Content | Improved: in the perk chart while the DLC is loaded |

## Items and Equipment

The [item browser](palm.md#spawner) is the base of this section: every item of the load order by plugin and type, with search. Cheat Terminal's groups become filters and curated groups in it.

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| Weapons [160] | Guns (pistols, rifles, shotguns, pipe), energy (laser, plasma, other), explosives (thrown, placed, launched), heavy, melee (bladed, blunt, unarmed). Named variants: Automatic, Scoped and Short Assault Rifle, the Handmade's configurations, uniques | Improved: the Weapons type with the same groups, guns in pistols, shotguns and rifles, melee by its hands, explosives in grenades and mines, from the game's keywords and weapon types. A variant is a weapon with its mods, made with the mod browser of the next row |
| Mods [2010] | Loose mods for each weapon (guns, energy, bladed, blunt, other) and each armor family; legendary effects (weapon and armor); Cheat Terminal's own No Recoil, Rapid Fire and Automatic mods and their combinations, and Remove All Custom Mods | Improved: a mod browser for the held, equipped or chosen item: the mods that fit its attach points, from the load order, attached at once or added loose. Legendary effects the same way. The custom mods are replaced by [weapon cheats](#cheats) |
| Ammo [35] | Guns, explosives, energy, other. The amount is a setting | Improved: the Ammo type with an amount beside Add |
| Apparel [301] | Factions, pre-war, wasteland, super mutant, dog, gloves | Improved: the Armor type's Apparel group, in subgroups by body slot (outfits, hats, eyewear, masks, gloves, accessories), from the armor's biped slots so a mod's items join. Dog and super mutant apparel stay, as items made for their race. Cheat Terminal's factions, pre-war and wasteland groups are not carried: no data marks them |
| Armor [96] | Raider, leather, metal, combat, synth, DC Guard, Vault-Tec security, power, unique | Improved: Armor type grouped by armor family, each in helmets, chest, arms and legs by body slot |
| Aid [180] | Drugs, health, radiation, Stealth Boy, meat, soups, pre-war, drinks, ingredients, other | Improved: the Aid type's chems, food and drinks groups, from the game's keywords. The finer groups are not carried |
| Misc [717] | 24 groups: pre-war money, bobby pins, magazines, bobbleheads, quest, bulk craftables, paint, military, garageware, science, chemistry, bottles, flesh and bone, bot models, toys, sports, vases, smokeables, readables, cookware, houseware, tableware, holotags, other | Improved: the Misc type with components and bobbleheads as groups, magazines a group of Books, each with "Add all". The other groups are not carried: the game has no keywords for them |
| Crafting [33] | Each component; Add Every Component, at the top or bottom by a setting | As in CT, with an amount beside Add. Add Every Component has a fixed place |
| Caps [6] | 100 to 6 928 128 | Improved: one amount and Add |
| Keys | Every key | As in CT, with DLC keys while loaded |
| Remove All Items From Player | Empties the inventory | Improved: keeps the Pip-Boy and quest items, run at once from its red row |

## Cheats

Each cheat is a switch that shows whether it is on; a cheat with a magnitude has it beside the switch. None is a perk: see [How the cheats work](features.md#how-the-cheats-work).

| Group | Cheat Terminal | This mod |
| --- | --- | --- |
| Inventory [12] | Infinite ammo; infinite grenades; infinite carry weight (not with Change Carry Weight); infinite thrown mines; always get legendary items; infinite items (consumed items come back, but a list of banned items) | As in CT, but infinite thrown mines: its perk raises `kModifyMaxPlaceableMines`, whose one use is Skyrim's rune limit, so Fallout 4 has no mine limit to lift |
| Gameplay [22] | God mode; one-shot kill; infinite AP; no spread; no sway; always critical; chem strength ×5 to ×100; infinite power armor battery; player essential; no time passes on fast travel | As in CT; chem strength is Longer chems, through Mod Spell Duration for a chem as vanilla Chemist: Cheat Terminal's perk multiplies `kModifyPositiveChemDuration`, where the game passes 0, and does nothing |
| Sneaking [6] | Easy lockpicking (any pin position opens); instantly unlock terminals, with a reactivation setting; perfect stealth | As in CT |
| VATS [4] | Perfect VATS accuracy; more stored critical hits (4 to 9999) | As in CT |
| Weapon | Cheat Terminal's own No Recoil, Rapid Fire and Automatic mods and their combinations, under Items and Equipment → Mods → Custom | Replaced: a switch each that changes the held weapon, applied again on each equip and load |

## Quests

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| Quest fixes [94] | One action per known vanilla quest bug, in 8 groups: main (13), Minutemen (22), Minutemen radiant (10), Brotherhood (12), Brotherhood side and radiant (8), Railroad (11), Railroad side and radiant (13), Institute (5). A fix moves an NPC to the player, sets a stage, unlocks a door, and so on; one changes the timescale | Replaced: the [quest browser](features.md#quests) sets any stage and moves to a quest's target, for any quest. The fixes are for players stuck in the story, little use for testing; copying them would need decompiling Cheat Terminal's fragments and gir489's permission |

## Game Alterations

### Levels, items and the world

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| Levels and perk points [12] | Add 1, 5, 10, 20, 50 or 100 levels, or perk points | Improved: an amount and Add |
| Item manipulation [9] | Two scratch containers: open, purge, copy 1 to 2. Making quest items droppable: "add held item to quest" potions, remove the quest status of the items in container 1, reset it for every added item | Not carried: the scratch containers and their copy and purge; a personal storage container is emptied from its own row instead. Making quest items droppable rests on Cheat Terminal's quest and scripts |
| Weather [7] | Clear, dark skies, dusty, foggy, misty, radiation storm, rain | Improved: every weather of the load order, CT's 7 first |
| Timescale | A list of rates | Improved: a slider over round stops, which hold CT's rates |
| Date and time [~100] | Month; day +1, −1, 1st, 15th, 28th; year +1, −1; hour +1, −1, every 3 hours; each with its current value | Improved: time of day, day, month and year as rows with sliders, the date written out in the help line |
| Position [~150] | Move the player along X, Y or Z by a step from 1 to 1000, in units, feet or metres (a setting) | Not carried: in VR, No clip moves you anywhere, and Teleport to the pointed spot is [added](features.md#navigation) for exact placement |
| Mysterious Stranger chance [18] | 10% to 100% | Improved: a slider |
| Teleport merchants [67] | 67 named vendors on alphabetical pages, with settlement merchants; they come to you or you go to them (a setting) | As in CT, the list as the mod's own data by place, Doctor Sun added, the six vendors who wait in a holding cell until their shop is built left out. Going is a button of its own, to the vendor's editor place where its reference is not in memory; Bring only where it is |
| Map markers | Show all; enable all for fast travel | As in CT |

### The player

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| Change appearance, change name | The looks menu; the rename menu | Not carried: in Fallout 4 VR the game's own character creation offers only the presets and the sex, and whether the looks menu works in the headset is not known; the console's `showlooksmenu` remains |
| Movement speed, animation speed, jump height | 0.25× to 10× | Improved: a slider each |
| Height | 11 presets from Micro to Nonsense | Improved: a slider whose stops are the presets |
| Carry weight | +0 to +5000, not with infinite carry weight | Improved: a slider |
| Pacify chance | 20% to 100% | Improved: a slider |
| Heal player; power armor never breaks | | As in CT |

### Survival

Shown in Survival mode, as in CT.

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| Saving | Request a save or an autosave; automatic saving on or off | Replaced: Save here (Developer » Checkpoints and the front page) saves in Survival. The game's Settings menu has the autosave options |
| Survival rules | Fast travel; stimpaks heal limbs; companions heal; encumbrance effects; each set again at every load by a quest | As in CT, each a setting of the config the mod writes at every load of a Survival save |
| Damage | Incoming and outgoing damage ×0 to ×10 | Improved: a slider each |
| Cell respawn | Hours to respawn a cell, and a cleared cell: 0 to 72 (the vanilla multipliers, which its menu labels hours) | Improved: a slider each in days, over stops that hold both modes' defaults |
| Re-enable Survival mode | Lowers the game's "Survival Denied" stat; the player picks Survival in the game's menu | As in CT: Allow Survival again |
| Surviving a load | Toggles applied again on each load; the console allowed in Survival | Replaced: cheats last for the session, and stay on across a checkpoint loaded from the panel ([classes](features.md#operation-classes)). Whether Survival blocks what the mod does is [open](open-questions.md#survival-mode) |

### Workshops

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| Spawn settlers [10] | Random, male, female, ghoul male, ghoul female, guard, Minuteman, male and female Minuteman, brahmin | As in CT, with the DLC's (Far Harbor, Vault-Tec, Nuka-World's raiders), in the settlement you are in and assigned to it, only there, and taken out of it by Remove; at the pointed spot with milestone 16 |
| Spawn workbenches [5], trade caravan post | Weapon, armor, power armor, chemistry, cooking | As in CT, part of the settlement you are in, or outside one gone as its cell unloads, the trade caravan post only in a settlement; at the pointed spot with milestone 16. No Workbenches persist: one placed in a settlement is the settlement's, as anything built there |
| Build size | ×2, ÷2 | As in CT |
| Happiness, repair, components | Happiness to 100, repair items, add every component to the workbench: at the current workshop or all | At the settlement you are in only; all workshops at once is not carried |
| Unlocks | Add every material and workshop unlock | As in CT |
| Clean up | Delete all scrap items, or store all workshop items in the workbench, at the current workshop | Not carried: one script per action |

### Companions

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| Custom companions | Add a male, female or synth companion; dismiss it | Not carried: they are Cheat Terminal's NPCs and quest |
| Teleport [13] | Each vanilla companion; they come or you go (a setting) | As in CT; coming or going is a choice in the action |
| Companion cheats | Infinite ammo, infinite carry weight, power armor never breaks, essential; kept on the actor in the save | As in CT, held on the companion they were turned on for, for the session; infinite carry weight a temporary modifier, not Cheat Terminal's perk. Essential not carried: the Followers quest's alias makes a companion essential |
| Affinity, SPECIAL, height, speed | Unlock the next dialogue; each stat to 1, 5 or 10, ±1; height presets; speed 0.25× to 10× | Affinity as in CT. SPECIAL, height and speed: the actor page's values, for any actor ([milestone 18](features.md#changing-actors)) |
| Fixes | Stop attacking you; change appearance; out of power armor; stuck on the floor | Not carried: one script per fix, as the [quest fixes](#quests) |
| Target | The current companion | Improved: the current companion, or the actor pointed at |

### Factions, the Merchant, unlocking

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| Reputation [22 factions] | Major (Brotherhood, Institute, Minutemen, Railroad), minor (Atom Cats, Covenant, Gunners, Goodneighbor guards, raiders, Diamond City security, Ironsides), creature (11): neutral, enemy, ally, friend; all of Fallout4.esm, set through Papyrus `SetEnemy` / `SetAlly` against PlayerFaction and the player-enemy and expelled flags | As in CT, through the engine functions behind those natives; Friend read from the faction's data (Papyrus reports it as Neutral). Any faction of the load order is [added](features.md#changing-actors) |
| The Merchant | A vendor who comes to you: trade, reset stock, reset inventory. Settings: which goods (weapons, throwables, clothing, armor, power armor, ammo, crafting, consumables), how it teleports | Replaced: [Teleport merchants](#levels-items-and-the-world) brings a real vendor to the player. A vendor of the mod's own would need a plugin |
| Unlock nearest | Door, terminal or container; or potions that do it later | Improved: unlock what is pointed at, or the nearest. The potions are not carried: Unlock is kept as a favorite |

## Personal Storage

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| Storage [8] | Containers that open from the menu: weapons, armor, ammo, aid, misc, general 1 to 3 | Not carried: they are Cheat Terminal's own containers, and no vanilla container can be one ([backlog](backlog.md#items)) |

## Move to Location

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| Places [276] | Map markers in alphabetical groups: Commonwealth (140), Boston (100), Cambridge (17), Glowing Sea (19), curated marker references moved to with Papyrus `MoveTo`. DLC places in their own menus | Improved: every map marker of the load order, by worldspace and alphabetical, with search, discovered or not |
| Custom [60] | 30 slots: set a slot to here, move to a slot | Improved: named saved places, as many as wanted, kept across saves |
| Debug cells [14] | QASmoke, DebugCompanions, DebugJPSA, DebugRange, CTEST, 8 unused cells, each by its COC marker; Leave Debug Rooms | As in CT, with the DLC's debug cells, without Leave Debug Rooms: a Go to a map marker or a bookmark leaves a cell, and keeps the progress. Any interior cell is [added](backlog.md#navigation) |

## Downloadable Content

The DLC have no sections of their own. Their items, perks, map markers and NPCs join the general features (item browser, perk chart, Move to, Spawn NPC) while the plugin is loaded, and their companions and merchants join the teleport lists. Places without a map marker (DiMA's memories, the Cappy locations) come from the mod's own list of places. The actions that are only a DLC's own are not carried: each is one of Cheat Terminal's scripts.

| DLC | Cheat Terminal | This mod |
| --- | --- | --- |
| Automatron [159] | Items, mods, robot repair kits; 4 places; map markers; add all robot unlocks; teleport Ada, Isabel Cruz; spawn NPCs | Improved: the general features; Ada and Isabel Cruz in the teleport lists. Not carried: add all robot unlocks |
| Wasteland Workshop [2] | A shipment of 100 or 200 concrete | Improved: the item browser, with an amount |
| Far Harbor [612] | Perks; items, the Islander's Almanac, keys, quest items; map markers; craftable and workshop unlocks; teleport Old Longfellow and merchants; places with DiMA's memories; spawn NPCs; spawn a Far Harbor settler | Improved: the general features; Old Longfellow and the merchants in the teleport lists; the settler with the [workshops](#workshops)' settlers. Not carried: the craftable and workshop unlocks |
| Contraptions Workshop [191] | Armor, mods, misc items (firework shells, flares, steel balls) | Improved: the item browser |
| Vault-Tec Workshop [28] | Apparel, misc items; the experiment to build (4); unlock every Vault-Tec workshop item; enable the Vault 88 marker; move to Vault 88; spawn a Vault-Tec settler | Improved: the general features; the settler with the [workshops](#workshops)' settlers. Not carried: the experiment to build, the workshop unlock |
| Nuka-World [907] | Perks; items; teleport Gage, Katelyn Alden; map markers; workshop; robot, Nuka soda and Project Cobalt unlocks; force open Bradberton's security door; Broadsider for every arcade game; skip Home Sweet Home; refill the gangs' tribute chests; unlock every robot part; places with Cappy locations; spawn NPCs | Improved: the general features; Gage and Katelyn Alden in the teleport lists. Not carried: the unlocks, Bradberton's door, the arcade, skipping Home Sweet Home, the tribute chests |
| Next Gen Update [450] | Hellfire and X-02 power armor, Tesla Cannon, Heavy Incinerator, Makeshift weapons, Enclave remnants, Halloween workshop | Not carried as a section: what the plugin adds shows in the general features, if it loads |
| Fallout London [2193] | Items, perks, game alterations, places, spawn NPCs | Not carried as a section: what the plugin adds shows in the general features, if it loads |

## Mods

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| Weapon mods [1376] | 17 weapon mods found by plugin (Browning Hi-Power, Assault Carbine, AQUILA, G36, RU556, M1 Garand, M60, MG42, Desert Eagle, RPD, AUG, G3, Wattz, Alien Assault Rifle, SCAR-H, FACTOR, PL-14): their weapons, mods, ammo, and moving to where the mod places them | Replaced: the item and mod browsers list any mod's items by plugin. The places are not carried |
| gir489's weapons | Cheat Terminal's own weapons and apparel, shown by a setting | Not carried: they are Cheat Terminal's content |

## Spawn NPC

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| Spawn grenade | A grenade that spawns the chosen NPC where it lands | Replaced: the NPC spawns at the pointed spot |
| NPCs [47] | 10 groups: animals, synths, raiders, robots, bugs, Gunners, Brotherhood, Minutemen, ghouls, super mutants; DLC NPCs in DLC menus | Improved: any NPC of the load order, a curated list of the mod's own first; a count per spawn |
| Fighter grenades [8] | Deathclaw, Liberty Prime, Mr. Gutsy, Sentry Bot, Behemoth, Synth, La Cucaracha, Brotherhood power armor: an ally that fights for a while (5 s to 5 min) | Replaced: any NPC spawned as an ally at the pointed spot, and taken away by Remove spawned. No timer |
| Affinity | Temporary ally, companion, foe | Ally, default (as the record has it) or foe, a choice per spawn. Companion is milestone 18's, [open](open-questions.md#dll-only) |
| Spawn and leave effects [11] | Teleport, debug, mini nuke, bottlecap mine, smoke screen, plasma ball, kersploosh, bird, sandbags, goop and guts, green boom | Not carried, with the grenades |
| Dismiss follower | Custom companions only | Not carried, with the custom companions |

## Configuration

| Setting | Cheat Terminal | This mod |
| --- | --- | --- |
| Amounts to give | Ammo, crafting, aid, throwables, misc: 1 to 10 000 | Replaced: an amount beside each Add, remembering the last one |
| Add Every Component at the top or bottom | | Not carried: it has one place |
| Show gir489's weapons | | Not carried |
| Stored VATS criticals, chem strength | | Replaced: beside their cheat, chem strength as Longer chems' duration |
| Instantly unlock terminals reactivation, workbenches persist, the level 11 SPECIAL cap | | A setting each, in Mods Config FO4 VR, but workbenches persist: one placed in a settlement is the settlement's |
| The Merchant's goods | | Not carried, with the Merchant |
| Position units | | Not carried, with Position |
| Companion and merchant teleport method | | Replaced: a choice in the action |
| Pip-Boy closing methods | How the terminal leaves the Pip-Boy before moving or opening storage | Not carried: the panel is not in the Pip-Boy |
| Fighter duration, spawn and leave effects | | Not carried, with the fighter grenades |
| Read Me pages on or off | | Replaced: the help line |

## Getting the terminal

| Feature | Cheat Terminal | This mod |
| --- | --- | --- |
| Portable terminal | A holotape and a workshop recipe place the terminal; "Give portable terminal" | Replaced: the panel opens from [Mods Config FO4 VR's quick launch](README.md#mods-config-fo4-vr) |
