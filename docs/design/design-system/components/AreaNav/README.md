The area list: the search as its header (`SearchField`), then Favorites and the seven areas, and the selected area's pages under it. While the search has a query, it keeps only the pages with a match (`SearchPage`).

- Mods Config's tree, two levels. An area that has pages has an arrow; selecting it expands it to its pages and opens its first page. A page is a row under it, set in by `space-4`. Only the open area is expanded. Every row keeps the arrow's column, so names line up.
- The open page is the selected bar: solid `green`, `on-green` text, ending in the 10 px tip. Its area stays expanded and is not selected. Favorites, the one area with one page, has no arrow and is itself selected. Every other area has pages: a page that stands alone (Quests, Inspect, Checkpoints) goes under the area it fits, not at the top.
- Where the mod has something on (a cheat, an override), the row shows the amber dot after its name, as Mods Config's tree: on each page of the open area, and on a closed area for any of its pages. No count: the front page lists the changes.
- About ten rows fit; past that the list scrolls under a position bar, and the open page is scrolled into view.
- An area or page whose milestone has not shipped is left out, not disabled.

The areas and their pages, in the list's order, each page with its milestone in the mod work plan (`bl`: the backlog), then what it holds:

| Area | Pages |
| --- | --- |
| Favorites | (one page: every favorite action, by area) |
| Items | Browser (3); Mods (9): mods and legendary effects; Power armor (9): a set placed ready to enter; Kits (9): the kits of ItemKits.toml by section; Bulk adds (3); Storage (14): personal, scratch and vanilla containers |
| Player | Cheats (4); Character (4): health, AP and radiation, carry weight, movement, SPECIAL, level, XP, perk points, and the chances (14); Perks (4); Actor values (18), with status effects; Reputation (14): standing with Cheat Terminal's factions; Appearance (14): the looks menu, rename, height |
| Navigation | Map markers (5); Bookmarks (5); Test cells (5); Settlements (14): each settlement's workbench |
| World | Time (7); Weather (7); Difficulty (7); Quests (13): the quest browser, each quest a page under it (`QuestPage`); Toggles (18): world toggles, clearing the area; Survival (14); Workshops (14) |
| Actors | Spawn (6); Companions (14): teleports, cheats, affinity and values; Vendors (14): each comes to you or you go to them |
| Target | Nearby (15): the references near the player, to pick one; Inspect (17): the picked reference; Actor (18): the picked actor's AI, state, factions, equipment and values |
| Developer | Console (2); Checkpoints (10): the named saves; Debug views (12): the references near you, drawn in the world; Damage (12): the damage readout and the last hits; Globals (bl); Game settings (bl), with INI settings; Events (bl) |

The areas come in the order a test session uses them, not in the order of Features: what you add and change first, then where you go and what you set, then what you spawn and pick, then the tools.

Its width is `nav-width`, 6 units, by default: the config's `[Panel]` `fAreaListWidth` (4 at least), for area and page names a translation makes longer. On flat, dragging the gap beside the list sets it. A panel too narrow for it shows it narrower, leaving the page 18 units.

Milestones decide what shows: a phase 1 build has Favorites, Items (Browser, Bulk adds), Player (Cheats, Character, Perks), Navigation (Map markers, Bookmarks, Test cells), World (Time, Weather, Difficulty), Actors (Spawn), and Developer (Console); the spawns of the session are on the front page. The rest comes with its milestone in the mod work plan.
