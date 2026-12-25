Developer » Leveled lists: the lists the game picks loot and creatures from, as it holds them in this session, each opening a page of its own. For testing a mod that adds to the vanilla lists, often by a script: is its entry in the list now, and does it come out at this level.

**The list of lists**

- **At the top**, scrolling with the list, under the folding filters heading (`SectionHeader`), "Fallout4.esm · Items": **From** (`SourcePicker`), All plugins, then each plugin with lists in load order; and **Type**: All, Items, NPCs. Each option has its count.
- **Sections** by what the lists give, folding, each with its count: **Items**, **NPCs**. In each, the lists by editor ID, which is all the name they have; one the game keeps no editor ID for by its form ID.
- **Rows**: the editor ID and **Open**, a level down. No star: opening a page is not an action. The help line has the form ID and the plugin.
- **Search**: by the words of an editor ID ("raider pipe") or a form ID, as the quests'.

**A list's page**, a page under it, its name the fourth crumb (`QuestPage` has the rules of such a page):

- **The list**, a read-only table (`InspectList`'s `prop-row`): Picks, how a roll picks among the entries by the list's flags (one of the highest level up to yours, one of any level up to yours, or every one), with "each of a count on its own" muted after it; Chance of nothing, with the global that sets it; Plugin; Form ID.
- **Roll**, in an amount (1 to 100): the console's `additem` of the list itself, once a roll, so the game picks at the player's level and the items come out with their mods and legendaries as from a container. The result names what came out: "Rolled LL_Ammo_38 5 times: 120 .38 Round." For a list of NPCs, **Spawn** (1 to 20): in front of the player or where they point, by `NpcSpawnPage`'s Where under it, one spawn of the front page's Spawned this session, with Remove. Both persistent, with a star, which keeps the list and the amount.
- **Lists in it**, under a folding heading with their count: each its editor ID, the `Script` tag on one a script added, its level, count and chance of nothing muted beside **Open**, which opens its page. **Back** goes to the list it was opened from, as it was left; the Leveled lists crumb goes to the list of lists.
- **Items**, or **NPCs**, under a folding heading with their count: read-only lines, the level as the key, then the count and the name ("24 × .38 Round"), its chance of nothing and "added by a script" muted after it. The help line has the form ID.
- Entries are from the lowest level, one level's in the list's order. The page reads its list again every second, so what a script adds shows.
- **Empty** (`EmptyStates`): a list with no entries says it gives nothing.
