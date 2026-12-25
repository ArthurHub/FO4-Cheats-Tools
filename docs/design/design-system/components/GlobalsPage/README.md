Developer » Globals: the numbers scripts, quests and conditions read, by editor ID, each with its value now, changed in its row and put back. For testing a mod: quests gate on globals, and mods keep their toggles, chances and counters in them.

- **At the top**, scrolling with the list, under the folding filters heading (`SectionHeader`), "Fallout4.esm · Not zero": **From** (`SourcePicker`), All plugins, then each plugin with globals in load order; and **Show**: All, Switches (0 or 1), Not zero, Changed. Each option has its count.
- **Show goes by the values as the page is shown**, or a filter picked: a row whose value changes stays until then, so nothing moves under the ray.
- **One list** by editor ID, which is all the name a global has, with no section heading.
- **Rows** are `ValueRow`s, never amber: a value set is not a cheat that is on.
  - A slider, as nothing says a global's limits, over a range made for its value: from 0, or from as far below it for a negative one, to a round number at least twice the value it has or started with. Whole numbers go to at least 10, by 1 (by 10 and up on a long range); one with decimals in steps of its size.
  - The value box types the exact value, past the range too, and with decimals.
  - Under **Switches**, Off and On.
- **Reset** in the slot, only while the value is not the one from before the first change in the session, puts that one back. The slot is empty otherwise, and has no star: a value is not an action to keep. The other value rows have no Reset, as their page has the game's default in the help line; a global has none.
- **The help line** has the form ID and the plugin, that the save keeps a change, and the value from before: "(It was 20)". A constant is in no save: a load puts it back, which the line says.
- **Search**: by the words of an editor ID ("time scale") or a form ID, as the leveled lists'.
- **Empty** (`EmptyStates`): with nothing the filters have, one muted line.
