Developer » Game settings: the game's own settings by name, each with the value the game runs with. For finding what a number of the game is, trying another, and seeing whether an INI edit took.

- **At the top**, scrolling with the list, under the folding filters heading (`SectionHeader`), "Game settings · Decimals": **Source**: All, Game settings (which plugins set), INI settings, Preferences (the INI settings the game's menus change); **Type**: All, Decimals, Whole numbers, Off or On, Texts, Colors, as the first letter of a name tells the game; and **Show**: All, Changed. Each option has its count.
- **Sections** by source, folding, each with its count. In each, the settings by name, an INI one's with its section after a colon.
- **Rows** are `ValueRow`s, never amber, by the setting's type, as `GlobalsPage`'s:
  - a number: the slider over a range made for its value, and the value box, which types past it;
  - a switch: Off and On;
  - a text: the text input;
  - a color, and every INI setting and preference: the value alone, read only. An INI setting may be read once at the start, and the game writes a changed preference to its file.
- **Reset** in the slot, only while the mod holds the setting at another value than the game's, on this page or by a cheat (jump height, no fall damage). It puts the game's own back, which turns such a cheat off.
- **The help line** says that a load puts a change back, as no save has settings, has a text whole, as its row may cut it, and the game's own value: "(It was 90)".
- **Search**: by the words of a name ("jump height") or the name itself.
- **Empty** (`EmptyStates`): with nothing the filters have, one muted line.
