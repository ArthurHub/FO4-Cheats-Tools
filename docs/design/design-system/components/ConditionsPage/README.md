Developer » Conditions: why a perk, a package or an effect does not work. A form's conditions, evaluated now, line by line: which holds and which does not. The Creation Kit and xEdit show the conditions, not their value in the game. Read-only.

**The list**

- **Sections**, folding, each with its count: **Your AI package**, the one the game runs you by; **Effects on you**, those with conditions, each with its spell's name muted; **Perks**, the perk chart's by name. What the player has is read again twice a second, so an effect that ends leaves the list.
- **Rows**: the name, a tag, `Holds`, `Does not hold` or `Not known`, and **Open**, a level down. A perk's is of the rank you take next: its conditions and its level, not the perk points. No star: opening a page is not an action.
- **Search**: by the words of a name.
- **A quest's** conditions are on the quest's page (`QuestPage`), by **Conditions** with Open, as the quests have a list of their own.

**An owner's page**, a page under it, its name the last crumb ("Conditions" under a quest):

- **What it is**, a read-only table (`InspectList`'s `prop-row`): Name, Plugin, Form ID.
- **Each list of conditions** under a heading: a package's; an effect's spell's, which the game asks again and again, and the effect's own, asked as it is put on; each of a perk's ranks, then each rank's entry points'; a quest's dialogue's, its own on its event, and those of the Story Manager's nodes. A list with none is left out.
- **Now**, first: whether the list holds as a whole, as the game combines it: each run of lines tied by or holds where one does, and every run has to.
- **The lines**, in the order of the record, each with If, and, or or in a narrow column, the condition as `QuestPage` writes it, what it is asked of muted after it, and its result at the right: True in green, False in red, Not evaluated muted. The help line has the line whole, with why where it was not evaluated: it needs a quest's alias, a running package's data or an event, which are not at hand. Such a line leaves the whole not known only where the others do not settle it.
- A perk's rank has its level as a line, which the game asks beside the conditions.
- **A perk's entry points**, after its ranks: each list as a tab of the Creation Kit, headed "Rank 1, Mod Attack Damage: Weapon". The perk owner's is asked of the player and the target's of the picked actor; any other's lines, as a weapon's, are not evaluated, and the help line says so. They are not in the row's tag, which is of taking the rank.
- Evaluated by the game's own functions, against the player, twice a second while the page is shown. An effect that ended says it is gone.
