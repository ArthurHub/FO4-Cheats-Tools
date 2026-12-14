# The first open reads no index

Type: task
Status: ready-for-agent

`GamePanel::open` tells every area module `onPanelOpened`, and each reads its index for the panel's search: items, mods, perks, map markers, weathers, quests, NPCs. In the VR test set (28 plugins) the first open stops the game thread for about 375 ms (opened 15:51:26.868, the NPCs read at 27.243; items 208 ms, mods 34 ms, NPCs about 90 ms), and more with a long load order. The markers are read again at the first open after each load. The player pays for every area at the first open, even one never visited.

Every view already reads its index the first time it asks: `ItemBrowserView::search` asks its host's `index()`, which reads it once. `onPanelOpened` only moves that cost to the open.

## Fix

- A page's index is read when the page is first shown, as its view asks for it.
- The search's indexes are read when the search first needs them: at the search field's first focus (the VR keyboard opening, flat's field taking the typing), so the wait comes as the player starts to type, not at the open. Without a focus the panel can see, at the first query.
- `AreaModule::onPanelOpened` becomes the search's hook (`onSearchStarted`), told by `ToolPanel` once a session, and its comment says so.

## Decision

At the search field's first focus. Spreading the reads over the frames after the open was considered and left out: it still reads what the player may never use.

## Check

The first open: the log has no index read. Items » Browse shown: the items read then. A search typed after a fresh open finds items, NPCs and quests, as now. The render tests: the search's counts as before, the indexes given by the test host.
