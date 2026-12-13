Navigation » Bookmarks: named places, kept across saves in the mod's own file, `Mods_Config\CheatsToolsFO4VR\Bookmarks.toml`.

- **Bookmark here:** a Name field on the framework keyboard ("Place, date and time", muted, while empty; the keyboard's Enter saves too) and **Save**: the cell or worldspace (by plugin and local form ID, as Favorites keep a form), the position and the facing of the player now (the player's heading, not the headset's). Leave the name empty and it is the place (the location, else the cell, else the worldspace), the date and the time ("Corvega Assembly Plant - 28 Nov 09:41", so the same place another day has a name of its own), so one press saves. A name is at most 40 characters and unique, case and accents ignored: one taken gets " 2", " 3".
- **Bookmarks**, newest first, a row each: the name, **Remove** (the row's second button, before Go: at once, as a bookmark is the mod's own data, not the game's), **Go**, and the star. The help line has the place, the facing (one of eight compass points) and when it was saved: "Nuka-Town USA, facing east; saved 28 November, 10:00." With none: "No bookmarks yet: Bookmark here saves where you stand."
- **Go** minimizes the panel and moves you there, as a map marker's Go.
- A bookmark whose plugin is not loaded, or whose plugin no longer has its place, is disabled, and the help line says which plugin; Remove still works.
- A Bookmarks.toml that is not TOML is not written over: the list says what is wrong, and Bookmark here and Remove refuse until it is fixed.
- Sharing bookmarks as a file is backlog.
