# Phase 2 commits

The commits of [phase 2](mod-plan.md#phase-2-sandbox), planned milestone by milestone as each starts. Numbering and status are the [work plan's](mod-plan.md#how-the-work-is-done): mod commits `M`, framework commits `F`, each `todo`, `in review` or `done`.

## Milestone 9: Mods and legendary

Done when: a mod of the load order is attached to the held weapon, a legendary effect added; a power armor set is placed ready to enter.

### How it is built

- **Checked first, from devbench.** Before any page, each route below is tried in the game on the test set: a mod attached to the held weapon, to a worn piece and to a carried stack, with two stacks of one weapon carried; a legendary effect attached, replaced and removed, and the name the game gives the item; a carried item equipped; the power armor pieces' family keywords; a frame placed with its pieces and a fusion core, and removed. What does not hold stops the milestone for a decision ([Open questions](open-questions.md#dll-only)).
- **The mod index is plain std**, as the item index: an entry is an object mod's plugin, local form ID and name, the kind of item it goes on (weapon or armor), its attach point, the slots it opens (its attach parent slots), its target keywords, its loose item, and whether it is a legendary effect (its attach point `ap_Legendary`); keywords by form ID, with a table of their editor IDs and slot names; unit tested. A thin game scan fills it from the data handler's object mod records, read on the first ask once the game's data is loaded, leaving out runtime forms and the mods of anything but a weapon or an armor (Automatron's robot mods); a mod's target keywords and loose item come from the game's maps by mod, which keep them off the record (`GetAllModAssociations`, `GetAllLooseMods`). A mod with no name is kept, for the slots it opens when attached and to know it is on, and never listed. A slot is named by its attach point keyword's name, as the workbench names it, unless it has none or one that starts with "No " ("No Material"), then by the keyword's editor ID ("ap_gun_Barrel" is "Barrel"); where two slots of one item would share a name, each takes its editor ID's ("Adjustable Receiver Pos X").
- **What fits** an item is the engine's rule (`Mod::CanBeUsedOnForm`), which the workbench applies before its recipe: a mod of the item's kind whose attach point is one of the item's open slots (its record's attach parent slots in its order, then those the mods attached to it open) and whose target keywords are all among the item's keywords, its instance's where it has its own, which count the keywords its mods add, else its record's; a mod with none fits any item of its kind. The mod attached in a slot is listed there whether it fits or not. Mods of any plugin, two of one name both listed; no recipe, perk, component or workbench. Legendary effects by the same rule, in the legendary slot, listed first: not the legendary quest's rules, which live in its script, so every combination the engine takes is listed; the vanilla ones have no target keywords. A legendary effect with no property changes nothing and is listed only where it is attached: Sim Settlements 2 puts 716 such descriptions on `ap_Legendary`, while every vanilla one has a property. A slot that lists no mod is left out, but Legendary.
- **Attaching** writes the mod to one stack as the game's own `ModifyInventoryItemMod` does, the backend of the Papyrus natives `AttachModToInventoryItem` and `RemoveModFromInventoryItem`, without their refusal of an item carried more than one of ("Can only mod singular items"): the game's `ModifyModDataFunctor` written to the stack at its place through `FindAndWriteStackDataForItem`, a stack of more than one split, the equipped one keeping its state; then an equipped stack is unequipped and equipped again, as `PostModifyInventoryItemMod` does, so the game builds it anew; a held weapon that was drawn and comes back holstered, as the re-equip at times leaves it on VR, is drawn again (`DrawWeaponMagicHands`). The run is pending until the inventory shows the mod on a stack of the item, equipped again where it was, its result naming the item as the game renamed it. Attach replaces the slot's mod, and the mod it replaces is not given back. A regular slot has no Remove: its standard mod ("Short Barrel", "No Muzzle") is the way back. A legendary effect's Remove is the same write, taking it off. A mod the game no longer finds in an item's list (a form ID of 0, as a plugin no longer loaded leaves one) is moved to the end of the list before the write, in place, the live mods keeping their order: the engine's `RemoveMod`, which an attach calls for the slot's mod and for those whose slots close, counts only the mods it finds and removes by place in the whole list, so a dead one before the mod would make it take off the wrong one. A dead mod applies nothing, so its place changes nothing in the game. Both games.
- **Add loose** adds the mod's loose item, the misc item the workbench gives back, through `items.add`: no action of its own.
- **Equip the item** equips the item picked through `ActorEquipManager::EquipObject`, as RobCo PALM does on VR, in place of what is held or worn in its slots: weapons and armor, not power armor pieces. No star and not the last action: it acts on the item picked, which neither a favorite nor Rerun keeps.
- **The target is not kept.** `items.attachMod`'s `item` and `stack` are target parameters (`ParamDef::target`), which a favorite and the last action leave out: run from Favorites or by Rerun, the mod goes on the held weapon, else on the worn piece it fits, and the run is refused, saying why, while nothing held or worn fits ("Not attached: nothing you hold or wear takes Long Barrel."), which its `check` tells Favorites and the front page. A star keeps the mod named for the item it was kept from ("Long Barrel · Combat Rifle").
- **Items » Mods**, as the design system has it (`ModsPage`), between Browser and Bulk adds: pinned under the folding heading, Item (the held weapon and the worn pieces always, a rule, then the other stacks carried that a mod fits, by name; each named as the game names the instance without its sorting tag, its detail held, worn, or "stack 2" for a second stack of one item) and Equip the item; then Legendary and a section per slot, folding with their counts (`SectionedList`), each mod an action row with the Attached tag, Add loose before Attach, and the star; the attached one's Attach disabled alone (the framework's `mainDisabled`, F21), and the attached legendary effect with Remove. A carried item is modded where it is, on its stack. The whole page scrolls as one pane. Item and the rows follow the inventory, the stacks read again every half second while the page is shown and after each run, not while a run of its own waits for the game, as the re-equip would show another item for a moment; the list keeps its place for the same item; the item picked and the folds are kept for the session.
- **Search:** the mods that fit the item shown, by name. A search does not change Item.
- **Kits with mods.** A kit's item takes `mods`, a list of mods each a form ID within the item's own plugin or `{ plugin, form }` for another plugin's: an item with mods is added a copy at a time, at most 100, each copy given its mods in order as Attach gives one (a part before the slot it opens), written to the copy as not equipped, so a split leaves the equipped state where it was. The add merges a copy into a stack alike and a write splits it off one, so the copy is followed by its build (its set of mods): the build that grew after the add, then after each write; copies of one build are alike. Each mod is checked against the copy as the game built it so far (`ModIndex::kitMod`): one its build has already is left, one not in the load order or that does not fit is skipped and counted in the result, as is one the write does not take. The add gives a copy the build its record's templates pick, which the mods go on top of. A weapon brings its ammo once in the kit's run, however many lines name it. An item without `mods` is added as before. The kits file is written with the shipped kits only when missing: a newer version's kits reach a player who deletes or renames it, as its header says.
- **The scope kits** join the shipped defaults, for testing scopes: a kit per weapon, "Hunting Rifle with scopes" under the Scopes section, each a copy of the weapon per optic of its sights slot (the reflex sights; the short, medium and long scopes; the short, medium and long night vision scopes; the short and long recon scopes where the weapon has them; no iron sights, glow sights or improved sights), with magazines of its ammo once, and the parts that make a rifle where it needs them (the laser and Institute guns' long barrel and full stock, the plasma gun's stock). The weapons: Hunting Rifle, Combat Rifle, Gauss Rifle, Laser Rifle, Plasma Rifle, Institute Laser Rifle, Laser Musket; Far Harbor's Lever-Action Rifle and Radium Rifle; Nuka-World's Handmade Rifle. A DLC's kit is listed without its DLC, its items skipped and counted. Their form IDs are read in the game with devbench's `mods`.
- **Power armor sets** come from the load order: its power armor pieces (`ArmorTypePower`, runtime forms left out) grouped by family, the token of their `dn_PowerArmor_<family>` keyword (`T45`), each in the slot its `dn_PowerArmor_<slot>` keyword names (Helmet, Torso, LeftArm, RightArm, LeftLeg, RightLeg). A family with a piece in every slot is a set, its id the token and its name from it, a hyphen between a letter and the digit after it ("T-45 power armor"); a DLC's or a mod's family is one while loaded. A family has several pieces in a slot (the DLC's and Sim Settlements 2's copies of T-51, Nuka-World's Overboss, Automatron's Tesla T-60 parts): a set takes, for each slot, the piece of the earliest plugin in the load order, then the lowest form ID, so the base game's. A piece of no family or slot (the frames' own armor, Sim Settlements 2's Algernon's) is in no set. The vanilla load order has five: Raider, T-45, T-51, T-60, X-01.
- **Place** puts a power armor frame 3 m in front of the player facing as the player does, so its back is to the player, or to a side where a frame stands there already: the first of two rows of five spots 1.5 m apart, from the middle out, right before left, with no enabled frame of the player's cell within 1.2 m (the first where every one is taken); it is persistent as a frame the player leaves is. A frame holds its set and fusion core as plain inventory: the core is fitted while it is in the frame's inventory, stays there as the battery while the frame is worn, and is full with no health extra data, as the pieces are at full condition. No furniture record is an empty frame (each of the 128 frames carries a preset set), so the frame is Fallout4.esm's `0x19DED9`, placed as the console's placeatme places it and disabled at once, its preset set taken out, the six pieces and a fusion core (Fallout4.esm `0x75FE4`) added, then enabled on a later frame (`TESObjectREFR::Enable`, as the console's enable calls it, VR address tested), so its 3D loads from the set: an enable in the frame of the disable clears the flag but never loads the 3D, and a frame filled while shown keeps its old 3D until it loads again. The run is pending until the frame is enabled and its 3D loaded.
- **The spawn registry takes any reference the mod places**, each spawn of a kind (NPCs, a power armor frame): a frame is a spawn of its own once the game shows it, named by its set, and the front page lists it with Remove, which disables and deletes the frame with what it still holds (a piece the player took out stays the player's), and is refused while the player is in it ("Not removed: you are in it. Exit the power armor first."). The frame the player is in is the one the player's power armor extra data names while the engine says the player is in power armor (`lastUsedPowerArmor` stays empty while it is worn); entering disables its reference, and it stays listed, its help line saying the player is in it, and Remove every spawn keeps it and says so. As an NPC spawn, it lasts for the session.
- **Pages:** Items » Mods (`ModsPage`); Items » Power armor, a page of its own between Mods and Bulk adds, as Place puts a frame in the world where Bulk adds fills the inventory: one Sets section, a row per set in name order with Place and the star, the help line the plugins of its pieces (`PowerArmorPage`); Items » Kits, a page of its own between Power armor and Bulk adds, as the kits grow with what people add to `ItemKits.toml`: the kits in the file's order by the `section` each names (a kit with none in Kits; the shipped scope kits in Scopes), under a folding heading each where there is more than one, a row per kit with Add and the star (`KitsPage`); a placed frame in the front page's Spawned this session (`FrontPage`).
- **Actions.** Persistent: `items.attachMod` (`mod`; `item`, a carried item's form, the target; `stack`, its place in the item's chain of stacks, the equipped one by default, else the first), `items.removeLegendary` (`item`, `stack`), `items.equip` (`item`, `stack`), `items.placePowerArmor` (`set`). A loose mod is `items.add`, a kit's mods `items.addKit`'s, a placed frame's Remove `actors.removeSpawn`. `items.removeLegendary` is a Remove and `items.equip` no favorite, by `canFavorite`.
- **devbench:** `mods` lists the mods that fit an item (the held weapon, or `form` and `stack`), by slot, each with its name, plugin, local form ID, attach point, target keywords, loose item, whether it is legendary and whether it is attached; `raw` adds the item's record slots and keywords, its open slots and its instance's mods as the game holds them; `items` lists the player's weapon and armor stacks instead, each with its mods, legendary effect and the mods the game no longer finds. `powerArmor` lists the families, each with its pieces by slot, the set's first, and the slots it misses, the pieces of no family, and the frame records; with `ref`, a reference's inventory stacks, each with its equipped flag and health (a core's charge). `spawned` lists a placed frame as a spawn of its kind, whether the player is in it, and the frame the player is in.
- **Layers.** `src/items/`: the mod index, the fit rule and the power armor sets, plain std, unit tested. `src/areas/items/`: the scan, the actions, Items » Mods and Items » Power armor. `src/actors/SpawnRegistry` takes a spawn of any kind. The game's maps of the mods' target keywords and loose items are CommonLibF4VR's (F20).

### Commits

| # | Commit | Status |
| --- | --- | --- |
| M55 | This plan, and its decisions in the design docs | done |
| M56 | The mod index, plain std: the object mods, their slots and target keywords, what fits an item, legendary effects; unit tests | done |
| F19 | Framework: a Papyrus method called on a form, `callPapyrusMethod`, as the player's `AttachModToInventoryItem` | done |
| M57a | A run pending on the game: an action that `pends` answers Pending with a poll the registry asks each frame, until its result or its timeout, a save one kind of wait; unit tests | done |
| F20 | Framework: CommonLibF4VR's maps of the object mods' target keywords and loose items, checked on VR, and the loose items' 1.10.984 ID | done |
| M57 | The mods checked from devbench: the scan, `items.attachMod` through the engine's write to one stack, with two stacks of one weapon, `items.removeLegendary`, `items.equip`; devbench's `mods` | done |
| F21 | Framework: an action's main button disabled alone, `ActionAmount::mainDisabled` | done |
| M58a | A target parameter, left out of a favorite and of the last action; an empty form names nothing missing; unit tests | done |
| M58 | Items » Mods: Item, Equip the item, Legendary and the slots with Attach, Add loose and Remove; the legendary effects that change something, Attach's check; mods in the search | done |
| M59 | Kits with mods: an item's `mods` in `ItemKits.toml`, and the ten scope kits, their form IDs checked in the game | done |
| M60 | Power armor: the sets from the families' keywords, plain std; `items.placePowerArmor`, a frame placed with a set and a fusion core; devbench's `powerArmor`; checked in the game, the frames removed from the console | done |
| M61 | Power armor in the panel: Items » Power armor, a page of its own; the spawn registry taking a placed frame with Remove on the front page, refused while worn | done |
| M62 | Items » Kits, a page of its own: the kits out of Bulk adds, by a `section` each kit of `ItemKits.toml` names; the scope kits named "<rifle> with scopes" in Scopes | done |
| M63 | Remove every item runs at once from its red row, no confirmation: a destructive action that does not `ask` | done |

## Milestone 10: Checkpoints

Done when: a test set up by hand is saved under a name from the panel; loading it from the panel starts the test again, with its cheats, overrides and game settings still on; no action offers Save first.

### How it is built

- **Checked first, from devbench.** The console's `load "<name>"` run by the DLL loads a named save in VR with the panel minimized; what the mod holds on is put back after a load it started; a save's place and game time are read when it is made. Found in the game: `Console::ExecuteCommand` queues the command, which the game runs at its own point of a later frame (a load run in place from a task can hang the game, as devbench found); F4SE's pre-load message carries the save's bare name; a script mod that applies its own game settings at every load (Game Configuration Menu's jump height) writes over the mod's after F4SE's post-load message, so the mod keeps what it holds, checked every half second while it holds any; the game takes the player ID from the loaded save's file name, after its first `-` or `_` (`GetPlayerIDFromFileName`), so a checkpoint's file carries it, `Combat test (_8B197FC5)`, which the game's Load menu shows as it is; the wrist buttons of a minimized panel work after a load.
- **Save first goes.** The registry's Save first and the dialog's button are removed: a confirmation is Cancel and the verb (`ConfirmDialog`). The way back is a checkpoint made beforehand.
- **Saving** is `session.save` as today, the console's `save "<file>"`, pending until F4SE says the save is done, in a Survival save too: a cheats mod does not keep the game's rule that Survival saves only in a bed. The name is kept as typed, each `-` and `_` a space; left empty, it is the place alone ("Corvega Assembly Plant"), the date not in it, as the list shows when each was saved; at most 40 characters, and a name whose file is already used, case and accents ignored, gets " 2", " 3", so no save is written over. The file is the name with the character's player ID, `Combat test (_8B197FC5)`, so the game knows the character when it loads.
- **The list** is the mod's own file, `Mods_Config\CheatsToolsFO4VR\Checkpoints.toml`, plain std, unit tested: each save the panel made, its name, character, place, game time and when it was saved. The page lists the character loaded's, newest first; one whose save is gone from the game's saves folder (deleted in the game's Load menu) drops out.
- **Loading** (`session.load`, destructive, run at once as Remove every item, `ask` off): the panel minimizes, as Go does, the mod marks the load as its own (the save's name, matched at F4SE's pre-load message within 10 s, the mark dropped either way), and runs the console's `load`, answering at once; refused where the save is gone, a game menu takes the input or a save is being written. After it, the session tracker keeps the game settings it holds (jump height, the damage multipliers), turns back on what was on (cheats, overrides, debug views) by running each again, so Hold the weather and Freeze the time of day hold the save's weather and time, and keeps the last action; the help line says what is still on. Restore brings the panel back on the same page. A spawn saved with the game is the game's own after the load.
- **Deleting** (`session.deleteCheckpoint`, destructive, asking first): the game's own delete, `BGSSaveLoadManager::DeleteSaveFile` (F22), which its Load menu's Delete calls, so F4SE deletes the co-save too; then its entry in `Checkpoints.toml` goes. Found in the game: the game's list of saves is built as the Load menu opens and freed as it closes, so with no menu open there is no entry to take out, and the entry's own `DeleteGame` is never needed; refused where the save is gone, a game menu takes the input (the Load menu may show the entry) or a save is being written; failed where the file is still there after.
- **Developer » Session goes**: its Save is Save here, Where am I is devbench's alone, and its test switch, milestone 1's way to try a switch before any cheat existed, is removed with its `[Debug]` flag.
- **Pages**, as the design system has them: Developer » Checkpoints, Save here and the list, each save with when it was saved, short and muted beside Delete and Load ("6 Dec 09:41"), Delete asking first, Load outlined red and run at once (`CheckpointsPage`); the front page's Saves, Save here, the newest checkpoint with its time and Load and Every checkpoint with Open (`FrontPage`).
- **Actions.** `session.save` (persistent, no last action), `session.load` (`save`; destructive, no favorite, no last action), `session.deleteCheckpoint` (`save`; destructive, asking first, no favorite, no last action). devbench's `checkpoints` lists the file's saves with whether each is still on disk.

### Commits

| # | Commit | Status |
| --- | --- | --- |
| M72 | This plan, and its decisions in the design docs | done |
| M73 | Save first removed: the confirmation is Cancel and the verb; Save here's names as typed, else the place, never written over; Developer » Session and its test switch gone | done |
| M74 | Checkpoints.toml: the saves the panel makes, by character, a save gone dropping out; unit tests | done |
| M75 | Load checked from devbench: the console's load, the panel minimized, what is on and the game settings put back after it; devbench's `checkpoints` | done |
| M76 | Developer » Checkpoints: Save here and the list, each save's time beside Load, run at once | done |
| F22 | Framework: CommonLibF4VR's save delete, `BGSSaveLoadManager::DeleteSaveFile`, tested on VR, and the list entry's `DeleteGame`, checked | done |
| M76a | Delete a checkpoint: the game's own delete, asking first, its entry dropped from the file | done |
| M77 | The front page's Saves: Save here, the newest checkpoint with Load, Every checkpoint with Open | done |

## Milestone 11: Entry-point cheats

Done when: the cheats milestone 11 adds to Player » Cheats turn on and off, each listed on the front page while on and turned off by Reset and a load; one-shot kill, always critical, no spread (flat), no sway (flat), perfect VATS, more stored criticals, longer chems, perfect stealth and easy lockpicking through one hook that costs nothing while they are off.

### How it is built

- **Checked first, from devbench.** Before any page, each route is tried in the game on the test set ([How the cheats work](features.md#how-the-cheats-work)): the detour on `BGSEntryPoint::HandleEntryPoint` with perfect stealth alone, tried in the headset, then for each of its cheats the entry point's argument count, where its result lives and when the game reads it; then the detour in flat Fallout 4, with no spread; whether a terminal can be unlocked as it is activated and its menu opened; how an enemy spawned while the cheat is on is made legendary. What does not hold stops the milestone for a decision ([Open questions](open-questions.md#dll-only)).
- **The hook** is one detour, installed at the first load, in both games, that reads one flag while no cheat of it is on, so it costs nothing then. It takes a fixed number of arguments, more than any entry point passes, and forwards them all to the original unchanged (on x64 the caller owns the stack, so the extra slots are harmless). With a cheat on, it calls the original, looks the entry point up in a table of the cheats on, and writes over its result, or multiplies it, through the pointer at the entry point's argument count, at every call for the player or only where the call's spell is a chem, from the engine's own table of entry points: the engine's tables (each entry point's filter argument count and value type, each value type's result count) found from the function's own reads of them, the same code in VR and flat 1.10.163, 1.10.984 and 1.11.240; each cheat's entry points as Cheat Terminal's perks have them (no spread is `kModConeOfFireMult` at 0; one-shot kill `kModAttackDamage`, `kModTypedAttackDamage` and `kModPlayerExplosionDamage`; perfect stealth `kSetUndetectable`; easy lockpicking `kModLockpickSweetSpot` and `kIgnoreBrokenLock`), so each changes the player alone. devbench's `cheats` watches an entry point's calls, each with the code it returns to, and `effects` lists the player's active effects with their durations, read where VR lays them out. The table is plain std, unit tested. If the detour does not install, its cheats are disabled, saying why, and devbench's `cheats` says so; another route is a decision of its own.
- **The magnitudes**, chem duration (5, 10, 25, 50, 100; 5 by default) and stored criticals (4, 5, 10, 25, 100, 1000, 9999; 10 by default), are config values in `[Cheats]`, set from their rows under the cheat and saved, so the next session has them; a change is given to the cheat at once. Longer chems multiplies Mod Spell Duration (`kModSpellDuration`) for a chem (an ALCH with `ObjectTypeChem`), as vanilla Chemist does: Cheat Terminal's chem strength multiplies `kModifyPositiveChemDuration`, where the game passes 0 and no chem's duration comes from (found in the game: Buffout's 300 s unchanged whatever it gives), while through Mod Spell Duration Buffout's effects lasted 1500 s at ×5 and Jet's 100 s at ×10, a drink without the keyword its own. More stored criticals sets the count the player keeps (`kModVATSCriticalCount`), which the game reads only as the player's perk entries change (PlayerCharacter's `PerkEntryUpdatedEvent` handler, which never reads the event, the same in VR and flat), so the cheat calls that handler as it goes on and off and as its magnitude changes: the count read 0, then 10, 1000 and 0 again.
- **Read as a weapon is equipped.** The aim model's cone of fire (`kModConeOfFireMult`) is read as the weapon is equipped and kept, not at each shot, so a cheat of such an entry point equips the held weapon again as it is turned on or off (Items » Mods' re-equip, the weapon drawn again where it was). Found in the game: re-equipping called it three times, the game's 1.0 written over with the cheat's 0.
- **No spread is flat's alone.** A VR player's shots take no cone of fire: with the Submachine Gun's cone times 20 through the hook and `bIgnoreConeOfFireCalculationsForPlayer:VR` off, every shot landed where the gun pointed, tried in the headset. Its row is left out in VR.
- **No sway is flat's alone.** In VR the player's hands are the sway, and holding the breath smooths them, so a scope has no sway of the game's to take away. Its entry point is read each frame through a scope and set, and its row is left out in VR.
- **One-shot kill** goes through the hook, explosions too, and leaves World » Difficulty's sliders alone. **Perfect stealth** goes through the hook too, so no one detects the player while actors still detect each other.
- **Tried in VR (VRto3D):** one-shot kill killed a Raider in one hit; always critical turned the hit's critical chance of 1 into 100; perfect VATS showed the game's 95% cap and the critical meter filled. Easy lockpicking waits for a locked container.
- **No limit on placed mines is dropped.** Its entry point's one use is Skyrim's rune limit (`MagicFormulas::CalcMaxPlayerRunes`, a limit of 1), which placing 10 to 15 mines never called, every one staying: Fallout 4 has no limit on placed mines to lift, so Cheat Terminal's is redundant too.
- **Weapon in hand**: No recoil, Rapid fire and Automatic change the held weapon on each equip and load while on, the weapon's own values kept and put back when the cheat goes off, the weapon is unequipped, or a save starts (F4SE's pre-save message), then changed again after the save, so the save never keeps them. Rapid fire doubles a gun's fire rate and leaves a melee weapon as it is; Automatic sets the automatic flag. They write the instance's own data, else the weapon record's, which the game does not save but every copy shares while it is changed, as the help line says. In VR, No recoil holds the game's own `bUseRecoil:VR` and `bUseKickback:VR` at 0 instead, which stop the kick (tried in the headset); ROCK forces both on, and the help line says so. On flat, No recoil sets the recoil per shot of the aim model the game builds as the weapon is equipped (`EquippedWeaponData::aimModel`, its own copy of the aim model's data) to nothing, so the shared aim model form is left alone and the next equip builds it anew. Found in VR (VRto3D): the game reads the speed and the automatic flag as the gun fires, so a change takes effect at once without a re-equip; a Laser Pistol fired automatic and about twice as fast, the weapon switched in hand was changed and the one before put back, a save put the weapon back before it was written and changed it again on the next frame, and Reset put it back. Every fire rate the game works out divides by the weapon's speed (`TESObjectWEAP::GetShotsPerSecond`), so Rapid fire doubles it. The area modules have a save's two hooks for it, `onGameSaving` at F4SE's pre-save message and `onGameSaved` on the frame after the save.
- **Power armor**: Infinite fusion core keeps the core of the frame worn full, as infinite AP refills; Power armor never breaks puts `PowerArmorPreventArmorDamageKeyword` on the player while on, taken off before a save and put back after it. Found in VR: while the armor is worn the game keeps its charge and each piece's condition in the player's hardcoded actor values (`PowerArmorBattery`, `PowerArmorHeadCondition` to `PowerArmorRightLegCondition`, at 0x190 to 0x1C0 of the actor values' table), and writes them to the core and the pieces as the player steps out, so the core in the frame's inventory reads full while it drains. Infinite fusion core restores `PowerArmorBattery` to its maximum each frame while the player wears power armor: sprinting took it from 100 to 99.19 with the cheat off and left it at 100 with it on, the core coming out full. The keyword is the one Fallout4.esm's default object `PowerArmorPreventArmorDamageKeyword_DO` names, put on the player's reference (`TESObjectREFR::AddKeyword`, `RemoveKeyword`, their VR code the same as flat's): with three raiders shooting, the pieces lost condition with it off and none with it on while health fell by 30; a save made while it was on loaded with no keyword on the player, and Reset took it off.
- **Stealth and locks, Items**: Instant terminals unlocks a locked terminal as the player activates it, so its menu opens without the hacking game, at any level: the DLL hears the activation (`TESActivateEvent`, which names the terminal), which `TESObjectREFR::ActivateRef` sends before it calls the base object's `Activate` (VR `0x3F4A60` sends at `0x3F4ECC` and calls vtable `0x200` at `0x3F50B4`), where a terminal checks its lock and the hacking skill, and unlocks it there (`REFR_LOCK::SetLocked`, `TESObjectREFR::AddLockChange`, their VR code the same as flat's). Found in VR: a terminal on the Pip-Boy opens without the player sitting, and one above the hacking skill is refused before any sit, so Cheat Terminal's route, unlocking as the player sits and activating again, misses both; with the activation, the Federal Ration Stockpile's Master terminal opened straight to its menu at Hacker rank 1, with no entry point of the hacking skill set. The unlock is the game's to keep, as a hacked terminal's, and the cheat going off does not lock it again. Infinite items gives back an aid item (an ALCH) as the player uses it, one for each `TESEquipEvent` of the player's, on the next frame: a stimpak used with it on left the count as it was, and off it went down by one; Cheat Terminal's gives back any item the player loses with no reference and no container, ammo, grenades and a banned list left out. Always legendary drops holds the five vanilla globals Cheat Terminal's perk fragment sets (`ChanceLegendary`, `LL_EpicChance_Standard`, `LL_EpicChance_VendorBase` and `LL_EpicChance_Armor_Boss` at 100, `LL_ChanceNone_PowerArmorMod` at 0), put back when off and before a save, held again after it; a save keeps every global and a load sets each from it (a ChanceLegendary of 77 read 0 after loading a save made while the cheat held 100), so a load needs nothing of the cheat; tried in VR, a legendary enemy spawned from Actors » Spawn always dropped a legendary item; whether `ChanceLegendary` makes a plain enemy legendary is open: the leveled NPCs it is the legendary chance of (`LTPC`, with their legendary template `LTPT`, as `LvlRaiderMixed`) were not spawned with it on.
- **Player » Cheats**, as the design system has it (`CheatsPage`): four sections that fold with their counts (the panel's page rows, a page's `foldingSections`, its folds kept by the panel): Common first, with the most used (god mode, immortality, infinite ammo and AP, infinite carry weight, no clip, one-shot kill, no recoil, infinite items, infinite fusion core), open at first; Combat, Weapons and armor, Survival and exploration folded at first; a folded one with a cheat on dotted amber, the dot before its count (the framework's folding heading's mark: the preview's dot after the title would need a framework change), the folds kept until the game quits; a search shows the rows it finds in a folded section; a magnitude a value row under its cheat (`player.chemDuration`, `player.storedCriticals`, each saved to `[Cheats]`), amber while it is on, its slot empty; a hook cheat disabled while the hook does not hold, the help line saying why.
- **Actions.** Temporary switches `player.<cheat>`, each on the front page while on and off with Reset and a load. devbench's `cheats` lists each with its route, whether it is on and whether the hook holds.

### Commits

| # | Commit | Status |
| --- | --- | --- |
| M64 | This plan, and its decisions in the design docs | done |
| M64a | The plan reviewed: one-shot kill and perfect stealth through the hook, Longer chems, the detour's fixed arguments, both games; the weapon cheats and the keyword kept out of the save; instant terminals' route and fallback | done |
| M65 | The hook checked from devbench: the detour with perfect stealth alone, tried in the headset, a no-op while no cheat is on; each entry point's argument count and result found in the game; then flat; VR's recoil, a terminal's unlock, a legendary spawn | done |
| M66 | The hook's cheats: one-shot kill, always critical, no spread, no sway, perfect VATS, more stored criticals and longer chems with their config values, perfect stealth, easy lockpicking; longer chems through Mod Spell Duration for a chem, the stored criticals read again; no limit on placed mines dropped; the table unit tested | done |
| M68 | Weapon in hand: no recoil, rapid fire, automatic, on each equip and load, put back when off and around a save | done |
| M69 | Power armor: infinite fusion core, never breaks, the keyword off around a save | done |
| M70 | Instant terminals with its setting, infinite items, always legendary drops | done |
| M71 | Player » Cheats: the four sections, Common first and open, the others folded at first, the sections folding with the amber dot, the magnitude rows, the hook's cheats disabled if it does not hold | done |

## Milestone 12: Debug views

Done when: in VR, the bounds, axes and names of the references near the player are drawn in the world, each a switch listed on the front page while on and turned off by Reset and a load; a hit the player deals shows its damage where it lands, and every hit, dealt and taken, is listed on the page.

### How it is built

- **Checked first, from devbench.** Whether Fallout 4 VR fills the hit data of `TESHitEvent` for every hit, and what a beam weapon reports ([Open questions](open-questions.md#feasibility)); the references within a range found from the loaded cells, and what drawing 200 of them costs a frame.
- **Drawing** is CommonFramework's debug draw (`f4cf::debug`), each frame while a switch is on: a box from each reference's bounds (`nodeBounds()`), its axes (`nodeAxes()`), its name and form ID as a world label (`label()`), on top, through walls; untagged, so the framework's watch table shows no heading. The overlay is VR only: on flat it draws nothing, so the page's world rows are disabled, saying why.
- **Which references**: those of the loaded cells of the kinds **Kinds** picks (All but statics at first; Actors, Items, Doors and containers, Activators and furniture, Statics, All), within **Within** of the player (2, 5, 10, 25, 50 m; 10 at first), the nearest 200 when more, gathered again a few times a second, not each frame. Both are config values in `[DebugViews]`, set from their rows and saved, as the cheats' magnitudes are. The selection is plain std, unit tested.
- **Damage readout**: a sink on `TESHitEvent`, registered while the switch is on. A hit the player deals puts its health damage and limb as a label at the hit for 2 seconds (the debug draw's timed shapes, VR only); every hit dealt or taken by the player is recorded, the last 20, newest first, for the session: who and where, the damage to health of the total, resisted, the share blocked. The record is plain std, unit tested.
- **Two pages**, as the design system has them. Developer » Debug views (`DebugViewsPage`): Which references, Kinds then Within, settings never amber; then Draw, the three switches, the help line saying how many are drawn; every row disabled on flat. Developer » Damage (`DamagePage`), after it: the readout's switch and Last hits, a read-only table; it works on flat, with nothing drawn in the world.
- **Not here**: interaction zones are dropped; the collision view is in the [backlog](backlog.md#developer-tools); the skeleton and the readout on the target are milestone 19.
- **Actions.** Temporary switches `debug.bounds`, `debug.axes`, `debug.names` and `debug.damage`, each on the front page while on, off with Reset and a load, kept on by a checkpoint loaded from the panel. devbench's `debugviews` lists what is drawn, how many, and the hits recorded.

### Commits

| # | Commit | Status |
| --- | --- | --- |
| M78 | This plan, and its decisions in the design docs | done |
| M79 | Checked from devbench: the hit data, the references within a range, the cost of drawing 200; devbench's `debugviews` | todo |
| M80 | Nearby references: bounds, axes and names, with Within and References in the config, the nearest 200; the selection unit tested | todo |
| M81 | The damage readout: the hit sink, the damage at the hit, the last 20 hits; the record unit tested | todo |
| M82 | Developer » Debug views: Kinds and Within, then the three switches; disabled on flat | todo |
| M83 | Developer » Damage: the readout's switch and Last hits | todo |

## Milestone 13: Quest browser

Done when: a quest found by name, editor ID or form ID opens a page of its own with its status, stage, objectives and stages; a stage is set from its own stages after a question; the quest is started, stopped, completed or reset; an objective completed or failed; and the player moves to where the compass points for it.

### How it is built

- **Checked first, from devbench.** Whether a stage's log entry text is in the quest's runtime data; the values of the quest type field; how the shown objective's target is read; whether the lifecycle from the DLL matches the console's `startquest`, `stopquest`, `completequest`, `resetquest` and `setstage` ([Open questions](open-questions.md#feasibility)). What does not hold stops the milestone for a decision.
- **The quest index** is plain std, as the item and NPC indexes, unit tested: each quest's plugin, local form ID, editor ID, name and type, with the query (name, editor ID, form ID), read the first time the page opens. Status and stage are read live, as the page draws: running, completed or not running, the current stage, the done stages, the objectives and their states.
- **World » Quests** (`QuestsPage`): From and Type at the top of the list, Named quests only under Options (on; a session switch, `[Quests]` in the config), the quests in folding sections by status, each row with Open. The area list's search finds quests and opens a result's page.
- **A quest's page** (`QuestPage`), the first page under a page: the fourth crumb, Back to the list, Quests kept selected in the area list. The quest's table, Quest target with Go, Start or stop and Complete or reset, Objectives with Fail and Complete, Stages with Set.
- **Destructive**, each through `ConfirmDialog`, which uses setting a stage as its example: `quest.setStage` (`quest`, `stage`), `quest.start`, `quest.stop`, `quest.complete`, `quest.reset` (`quest`). No favorite, no last action.
- **Persistent**: `quest.completeObjective` and `quest.failObjective` (`quest`, `objective`), at once; `quest.goToTarget` (`quest`), a teleport that minimizes the panel, as every Go. None has a star, and none is the last action: a quest is reached from its page.
- **devbench:** `quests` finds quests by a query, a plugin and a type, with each one's status and stage; with `form`, one quest's stages, objectives and target.

### Commits

| # | Commit | Status |
| --- | --- | --- |
| M84 | This plan, and its decisions in the design docs | done |
| M85 | Checked from devbench: the log entries, the type values, the target, the lifecycle against the console; devbench's `quests` | todo |
| M86 | The quest index and its query, unit tested; status, stage and objectives read live | todo |
| M87 | The actions: set stage, start, stop, complete, reset, through the confirmation; complete and fail an objective; go to the target | todo |
| M88 | World » Quests: From, Type, Named quests only, the sections by status, the search | todo |
| M89 | A quest's page, the first page under a page: the crumb, Back, its table, target, lifecycle, objectives and stages | todo |

## Milestone 14a: Cheat Terminal's remainder, the player

Milestone 14 is split in five, 14a to 14e, so phase 3 keeps its numbers; this plan covers all five.

Done when: no survival needs and no time on fast travel turn on and off as cheats; the pacify and Mysterious Stranger chances are set; the 22 factions' relations are set.

### How it is built

- **Checked first, from devbench.** The chances' route ([Open questions](open-questions.md#feasibility)). What does not hold stops the milestone for a decision.
- **Two cheats** join Player » Cheats (`CheatsPage`): No survival needs and No time on fast travel, both in Survival and exploration, temporary, by the routes Cheat Terminal's perks take ([How the cheats work](features.md#how-the-cheats-work)).
- **Chances**, a section of Player » Character (`CharacterPage`): two value rows with their defaults.
- **Player » Reputation** (`ReputationPage`): Cheat Terminal's 22 factions as the mod's own data, `Reputation.toml`, the defaults embedded, as the item kits; each a choice stepper over Enemy, Neutral, Ally and Friend reading the game's relation.
- **Not here**: the looks menu and rename (Cheat Terminal's Change appearance, change name) are dropped, as [Cheat Terminal parity](cheat-terminal.md) says.
- **Actions.** Temporary switches `player.noSurvivalNeeds` and `player.noFastTravelTime`; persistent `player.setChance` (`chance`, `value`), `faction.setRelation` (`faction`, `relation`).

### Commits

| # | Commit | Status |
| --- | --- | --- |
| M90 | This plan, 14a to 14e, and its decisions in the design docs | done |
| M91 | Checked from devbench: the chances' route | todo |
| M92 | No survival needs and no time on fast travel; the chances on Character | todo |
| M93 | Player » Reputation: Reputation.toml, the factions' relations; unit tests for the file | todo |

## Milestone 14b: Storage

Done when: the eight personal storage containers open from the panel, and one is emptied after a question.

### How it is built

- **Checked first, from devbench.** The vanilla containers, in a cell the player never visits, that hold storage, and how one opens from the panel while its cell is not loaded ([Open questions](open-questions.md#feasibility)).
- **Items » Storage** (`StoragePage`): eight personal containers, each with Open, showing it beside the inventory, the panel minimized, and Empty, destructive, asking first (`ConfirmDialog`); the help line has how many items each holds. Cheat Terminal's scratch containers are not carried.
- **Actions.** Persistent `storage.open` (`container`); destructive `storage.empty` (`container`; asks; no favorite, no last action). devbench's `storage` lists the containers and their counts.

### Commits

| # | Commit | Status |
| --- | --- | --- |
| M94 | Checked from devbench: the storage containers; devbench's `storage` | todo |
| M95 | Items » Storage: open, and empty after a question | todo |

## Milestone 14c: Survival

Done when: the game's save and autosave run from the panel, in Survival too; the Survival rules are set; the cell respawn times are set; Survival mode is turned on again, if its route is found.

### How it is built

- **Checked first, from devbench.** Whether the Survival rules are saved by the game or are game settings; the cell respawn times' defaults and where they live; how Cheat Terminal turns Survival on again, and whether it needs a script of its own ([Open questions](open-questions.md)).
- **World » Survival** (`SurvivalPage`): Save now (Save) and Autosave now (Autosave), the game's own, which work in Survival; the rules as settings, toggles never amber, disabled outside Survival; cell respawn as two sliders over round stops in days that hold the game's default; Survival mode's Turn on, destructive, asking first, only if its route is found, else to the backlog and the section left out.
- **Not here**: automatic saving on or off; the game's Settings menu has the autosave options.
- **Actions.** Persistent `game.save`, `game.autosave`, and the settings as values; destructive `survival.turnOn`.

### Commits

| # | Commit | Status |
| --- | --- | --- |
| M96 | Checked from devbench: the Survival settings, cell respawn, turning Survival on again | todo |
| M97 | World » Survival: saving, the rules, cell respawn; Survival mode if found | todo |

## Milestone 14d: Workshops

Done when: in a settlement, the player spawns settlers assigned to it and places workbenches, listed on the front page with Remove, which takes a settler out of the settlement too; and runs the workshop actions on it; every workshop unlock is added anywhere.

### How it is built

- **Checked first, from devbench.** How the workshop whose area the player is in is found; the vanilla workshop script's own call that adds an actor to a workshop (`WorkshopParentScript`, `AddActorToWorkshopPUBLIC` as far as is known) and the one that takes one out, for Remove ([Open questions](open-questions.md#feasibility)).
- **World » Workshops** (`WorkshopsPage`), on the settlement the player is in, named first, every row but Every workshop unlock disabled outside one: settlers spawned in front of the player and assigned to it, workbenches placed, both in the spawn registry with Remove (`FrontPage`), whether a workbench stays after a load a setting in Mods Config; the actions Build size (Halve, Double), Happiness to 100 (Set), Damaged objects (Repair), Every component and Every workshop unlock (Add). Cheat Terminal's all-workshops scope is not carried.
- **Not here**: going to a settlement; Map markers has every settlement's marker.
- **Actions.** Persistent `actors.spawnSettler` (`kind`, `count`), `workshop.place` (`bench`), `workshop.buildSize` (`factor`), `workshop.happiness`, `workshop.repair`, `workshop.components`, each on the settlement the player is in; `workshop.unlocks`. devbench's `workshops` lists the workshops with their build size and happiness.

### Commits

| # | Commit | Status |
| --- | --- | --- |
| M98 | Checked from devbench: the current workshop, adding an actor to it and taking one out; devbench's `workshops` | todo |
| M99 | World » Workshops: on the current settlement; settlers assigned and workbenches placed, in the spawn registry; the actions | todo |

## Milestone 14e: Companions and vendors

Done when: any companion and vendor is brought to the player or gone to; the companion's cheats are turned on and off, held on that actor; its next affinity talk is unlocked.

### How it is built

- **Checked first, from devbench.** How the companion with the player is found; whether Essential on a companion is the actor's own flag the save keeps; whether a vendor or companion brought walks back by its own routine ([Open questions](open-questions.md#feasibility)).
- **Actors » Companions and Vendors** (`CompanionsPage`, `VendorsPage`): the lists as the mod's own data, `Companions.toml` and `Vendors.toml`, the defaults embedded; Bring and Go on each row. With you, a line first; Your companion, open at first: its cheats temporary, held on that actor and named on the front page ("Essential: Piper"), Essential persistent if the save keeps it; Next affinity talk with Unlock. The list under it.
- **Not here**: a companion's SPECIAL, height and speed; the actor page has them for any actor (milestone 18).
- **Actions.** Persistent `actor.bring` and `actor.goTo` (`actor`), `companion.nextAffinity`; temporary `companion.<cheat>` (`actor`).

### Commits

| # | Commit | Status |
| --- | --- | --- |
| M100 | Checked from devbench: the companion with you, Essential | todo |
| M101 | Actors » Companions and Vendors: the lists as data, Bring and Go; the companion's cheats and next affinity talk | todo |
