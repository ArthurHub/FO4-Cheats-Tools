# Reference mods are references, not targets

Cheat Terminal, RobCo PALM and the other mods studied (from November 2026) are a reference for what to build, not a list to match. A feature of theirs is carried when the mod's general features, built from the load order without a plugin, can carry it; a feature that is one of Cheat Terminal's scripts, rests on its own forms or content, or adds nothing in VR is not carried. Cheat Terminal runs in VR, so a player who wants what is not carried keeps it installed beside this mod.

## Considered options

- **Full Cheat Terminal parity**: each of its script-per-action features (94 quest fixes, the DLC's actions, the companion fixes) would be written again from its decompiled script, with gir489's permission, for features that help players stuck in the story more than they help testing.

## Consequences

- Cheat Terminal is read from `F4VR/Analysis/silver/Cheat-Terminal_*` in Modding-Reference (menu tree, perks, entry points). This mod ignores its perks: the front page and Reset cover only this mod's own changes.
- PALM's Spawner and Console (in RPS UI Framework since PALM 2.0) sit beside this mod's: with both installed, the player uses either.
- What is carried is built, or in a [ticket](../tickets/README.md) that names it as its source. What is not carried, and why:

### Cheat Terminal

| Cheat Terminal | Why |
| --- | --- |
| Infinite thrown mines | Its perk raises `kModifyMaxPlaceableMines`, whose one use is Skyrim's rune limit: Fallout 4 has no mine limit to lift |
| Chem strength through `kModifyPositiveChemDuration` | The game passes 0 there, so it does nothing; Longer chems uses Mod Spell Duration for a chem instead |
| Curated item groups: aid's finer groups, 21 of misc's 24 groups (toys, vases, ...), apparel's factions, pre-war and wasteland | No keyword or other data marks them |
| Quest fixes [94] | Replaced by the quest browser; the fixes are for players stuck in the story, and copying them needs decompiling Cheat Terminal's fragments and gir489's permission |
| Item manipulation: scratch containers, copy and purge; quest items made droppable | Rests on Cheat Terminal's containers, quest and scripts |
| Change appearance, change name | In Fallout 4 VR character creation offers only the presets and the sex; the console's `showlooksmenu` remains |
| Survival saving | Save here saves in Survival; the game's Settings menu has the autosave options |
| Workshop happiness, repair and components at every workshop at once | Only at the settlement the player is in |
| Workshop clean up (delete scrap, store workshop items) | One script per action |
| Custom companions, Dismiss follower | Cheat Terminal's NPCs and quest |
| Companion essential | The Followers quest's alias makes a companion essential |
| Companion fixes (stop attacking you, appearance, out of power armor, stuck on the floor) | One script per fix; a hostile companion is made friendly by the mod's own action |
| The Merchant | A vendor of the mod's own would need a plugin; Vendors brings a real one |
| The DLC's own actions (robot unlocks, Far Harbor and Vault-Tec workshop unlocks, the Vault-Tec experiment, Nuka-World's unlocks, Bradberton's door, the arcade, skipping Home Sweet Home, the tribute chests) | Each is one of Cheat Terminal's scripts |
| Next Gen Update and Fallout London sections | What the plugin adds shows in the general features, if it loads |
| Weapon mods' sections (17 mods by plugin) and moving to their places | The item and mod browsers list any mod's items by plugin |
| gir489's weapons and apparel | Cheat Terminal's content |
| Spawn and leave effects [11] | They go with the spawn grenades, which an NPC spawned at the pointed spot replaces |
| Settings: component order, show gir489's weapons, the Merchant's goods, position units, Pip-Boy closing methods, fighter duration, Read Me pages, workbenches persist | Their features are not carried, or the panel has no need (the help line replaces the Read Me pages; a workbench in a settlement is the settlement's) |
| Portable terminal (holotape, workshop recipe) | The panel opens from Mods Config FO4 VR |

### RobCo PALM

| PALM (RPS UI) | Why |
| --- | --- |
| The wheel itself (favorite weapons, aid and grenades to the hand, gestures) | Not a testing tool |
| Opening from the wheel or the ROCK Family Configurator holotape | The panel opens only from [Mods Config FO4 VR](../design/README.md#mods-config-fo4-vr) |
| The Spawner's All ammo source | All plugins with the Ammo type lists every round |

### Other mods

| Mod | Game | Not taken |
| --- | --- | --- |
| [Fallout 4 Cheat Menu](https://www.nexusmods.com/fallout4/mods/110913) (FCM) | Fallout 4, F4SE | The preview's 3D model; a master switch that leaves cheats on |
| [F4Settings](https://www.nexusmods.com/fallout4/mods/105617) (F4S) | Fallout 4, F4SE, PrismaUI | Teleport to workshops: Map markers has every settlement's marker |
| [In-Game Dev Tools](https://www.nexusmods.com/fallout4/mods/105619) (IDT) | Fallout 4, F4SE, PrismaUI | Load-order conflict scanning: previs, record overrides, leveled lists, scripts, navmesh ([not goals](../design/README.md#not-goals)) |
| [Modex](https://www.nexusmods.com/skyrimspecialedition/mods/137877) (MX) | Skyrim SE, SKSE | The blacklist; kits; multi-select |
| [Proteus](https://www.nexusmods.com/skyrimspecialedition/mods/62934) (PR) | Skyrim SE | Outfits copied between actors; renaming an item; control of an actor; edits kept as files; character save and switch, its death system, spell edits |
| Sandbox Room (SR) | Fallout 4, plugin | A cell of its own, which needs a plugin |
| [Better Console](https://github.com/kassent/BetterConsole) (BC) | Fallout 4 1.10.163 to 1.11, F4SE, its own `Console.swf` | The info tree of the console's selected reference (perks, factions, effects, actor values, equipment): a picked reference's details are [inspect](../tickets/inspect/spec.md)'s and [changing-actors](../tickets/changing-actors/spec.md)'s |
| [ESP Explorer AE](https://www.nexusmods.com/fallout4/mods/102223) (EE) | Fallout 4 1.11, F4SE, Dear ImGui | Comparing two records; collections and saved views; a query syntax (`plugin:`, `type:`, `damage>`); the F4SE log viewer; the loaded archives list |
| [Fusion Tools](https://github.com/Bryant-21/fusion-tools-fo4) (FT) | Fallout 4 1.10.163 and 1.11, F4SE, Fusion UI (Dear ImGui) | Engine Lab (streaming graphs, the terrain and material probe, memory stats); the camera FOV override; the logging probes of its Fallout 76 conversion; Actor Lab's animation graph watches, A/B snapshots and recipes; the notes and holotapes reader; form IDs copied to the clipboard; random encounters fired; batches of console commands; the console's output filter: every letter of a filter is a press on the VR keyboard, and scrolling the output serves |
