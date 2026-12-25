Items » Power armor: every power armor set of the load order, each placed in front of you ready to enter, a page of its own between Mods and Bulk adds, as Place puts a frame in the world where Bulk adds fills the inventory.

- **Where**, `NpcSpawnPage`'s, above the list.
- **Sets:** one section, a row per set in name order: "Raider power armor", "T-45 power armor", "T-51 power armor", "T-60 power armor", "X-01 power armor", then a DLC's or a mod's sets while its plugin is loaded. A set is read from the game data: a power armor family with a piece for each of the six slots; a family missing one is not listed. Each row is an `ActionRow` with a plain **Place** and the star.
- **Place** puts a power armor frame 3 m in front of you, or where you point, facing as you do so its back is to you, or to a side where a frame stands there already (1.5 m apart, then a row further), with the set's six pieces (helmet, torso, both arms, both legs) and a fusion core in it, ready to enter. The panel stays open, and the row's result comes once the game shows the frame.
- The help line has what Place does and the plugins of the pieces: "T-60 power armor: Places a frame 3 m in front of you with the six T-60 pieces and a fusion core, ready to enter. From Fallout4.esm. It stays in the save: Reset does not take it back." The result: "Placed T-60 power armor in front of you. The front page lists it, with Remove."
- The placed frame is a spawn: the front page's Spawned this session lists it with Remove (`FrontPage`). Persistent: Reset does not take it back, and after a load the front page no longer lists it, so it stays in the world.
- The star keeps Place with its set, and a Place is in the front page's Recent.
- A search finds a set by its name.
- Before the game's data is loaded the page says "No game loaded."; with no set in the load order, "No power armor sets in the load order."
- Later: each piece's condition (no ticket).
