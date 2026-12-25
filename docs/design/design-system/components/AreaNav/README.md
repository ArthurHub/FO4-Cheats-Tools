The area list: the search as its header (`SearchField`), then Favorites and the seven areas, and the selected area's pages under it. While the search has a query, it keeps only the pages with a match (`SearchPage`).

- Mods Config's tree, two levels. An area that has pages has an arrow; selecting it expands it to its pages and opens its first page. A page is a row under it, set in by `space-4`. Only the open area is expanded. Every row keeps the arrow's column, so names line up.
- The open page is the selected bar: solid `green`, `on-green` text, ending in the 10 px tip. Its area stays expanded and is not selected. Favorites, the one area with one page, has no arrow and is itself selected. Every other area has pages: a page that stands alone (Quests, Inspect, Checkpoints) goes under the area it fits, not at the top.
- Where the mod has something on (a cheat, an override), the row shows the amber dot after its name, as Mods Config's tree: on each page of the open area, and on a closed area for any of its pages. No count: the front page lists the changes.
- About ten rows fit; past that the list scrolls under a position bar, and the open page is scrolled into view.
- An area or page not built yet is left out, not disabled.

The areas and their pages, in the list's order, each page not built yet with its ticket under `docs/tickets/`, then what it holds:

| Area | Pages |
| --- | --- |
| Favorites | (one page: every favorite action, by area) |
| Items | Browser; Mods: mods and legendary effects; Stats: a weapon's or an armor's numbers, changed live; Power armor: a set placed ready to enter; Kits: the kits of ItemKits.toml by section; Bulk adds |
| Player | Cheats; Character: health, AP and radiation, addictions and diseases, carry weight, movement, SPECIAL, level, XP, perk points, and the chances; Perks; Effects: what is active, and the spells; Actor values (player-actor-values); Reputation: standing with Cheat Terminal's factions |
| Navigation | Map markers, every settlement's among them; Bookmarks; Cells; Test cells |
| World | Time; Weather; Difficulty; Survival: the rules, cell respawn, Survival allowed again; Workshops; Objects: the load order's world objects, placed where you point; Quests: the quest browser, each quest a page under it (`QuestPage`); Toggles: world toggles, clearing the area |
| Actors | Spawn; Companions: the companion with you, its cheats and affinity; Bring or Go; Vendors: Bring or Go |
| Target | Nearby (target): the references near the player, to pick one; Actions (target): what is done to the pick; Actor, Factions, Inventory, Effects, Animations, Actor values (target): what a picked actor does, which factions it is in, what the pick carries, what is active on it and its spells, any idle animation played on it (`SoundsPage`), an actor's values; Inspect (inspect): the picked reference |
| Developer | Console; Checkpoints: the named saves; Leveled lists: the lists loot and creatures come from, each list a page under it (`LeveledListsPage`); Globals: the numbers scripts and quests read; Game settings: the game settings, and the INI settings read only; Conditions: whether the conditions of your package, effects and perks hold now, each a page under it (`ConditionsPage`); Debug views: the references near you, drawn in the world; Damage: the damage readout and the last hits; Events: the game's own events as they come (`EventsPage`); What changed: a mark, and what differs since (`ChangesPage`); Sounds: any sound heard (`SoundsPage`); Snapshot (snapshot) |

The areas come in the order a test session uses them, not in the order of Features: what you add and change first, then where you go and what you set, then what you spawn and pick, then the tools.

Its width is `nav-width`, 6 units, by default: the config's `[Panel]` `fAreaListWidth` (4 at least), for area and page names a translation makes longer. On flat, dragging the gap beside the list sets it. A panel too narrow for it shows it narrower, leaving the page 18 units.
