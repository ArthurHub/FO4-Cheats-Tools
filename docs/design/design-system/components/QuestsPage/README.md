World » Quests (milestone 13): the quests of the load order, each opening a page of its own (`QuestPage`). Replaces Cheat Terminal's quest fixes: a stuck quest is moved on from its own stages.

- **At the top of the list**, scrolling with it as the whole page does, a `rule` under them, under the folding filters heading (`SectionHeader`) that sums them up ("Fallout4.esm · All types") with how many the list holds:
  - **From** (`SourcePicker`), a dropdown row: All plugins, then each plugin with quests in load order, each with its count.
  - **Type**, a dropdown row: All, then the quest types the game's records carry (Main, Side, Miscellaneous, the factions', the DLC's), and None for a quest with none, each with its count of From's quests. The values are read from the records, checked first.
  - **Options**, under a folding heading, folded at first: **Named quests only**, on by default, a switch for the session, as the item browser's Options. Off, the quests with no name (radiant, dialogue and system quests, hundreds of them) are listed by their editor ID.
- **Sections** by status, folding, each with its count: **Running**, **Completed**, **Not running** (never started, or stopped). In a section, the quests by name. No Status filter: folding a section is that filter.
- **Rows**: the quest's name and **Open**, which opens its page, a level down. No star: opening a page is not an action.
- **The help line** has the quest's type and plugin: "The Molecular Level: Main, from Fallout4.esm. Open shows its stage, objectives and stages."
- **Search**: the area list's search finds quests by name, by editor ID and by form ID, among From and Type's; a result opens its page.
- The quest index is read the first time the page opens after the game starts; a quest's status and stage are read as the page draws, so a quest that moved on shows it.
- **Empty** (`EmptyStates`): a plugin with no quests of the type says so in one muted line under the filters.
