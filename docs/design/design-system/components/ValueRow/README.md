One control per value: it shows the game's current value, and changing it changes the game.

- **Persistent**, every value (movement speed, carry weight, timescale, difficulty, SPECIAL, level): if the player set it, they want it. No amber, no Reset and an empty slot; the slider is the way back. The game saves it, so it outlives the session.
- **The game's default** is in the help line, after the help, as Mods Config has it: "(Default: 20)". It is the cue that a value was left changed, and the number to set it back to. A limit (the SPECIAL cap, a maximum health) is there too: "185 of 245".
- **A game setting** (jump height) is a value too, with no amber and no Reset. The game does not save it, so the mod puts back the game's value when a save loads, which the help line says: "A load puts it back. (Default: 90)".
- **A temporary value** (game speed) is a value row in `amber`, with the amber dot after its name, while it is not the game's own. The game does not save it: the front page lists it ("Game speed: 25%") with **Turn off**, and Reset and a load put back the game's own. Its slot is empty, as a value's.
- **A stat of an item** (`ItemStatsPage`) is amber while the mod holds it changed, with the dot, the value from before in a tag ("Was 33") and Reset in its slot.
- **An override** (holding the weather, freezing the time of day) is not a value row: it is a switch, a `CheatRow`, amber On while it holds. Reset turns it off, which releases it: the game chooses its own again. The front page lists it with **Release**.
- **A setting the game keeps as on or off** (a Survival rule, Automatic saving) is Mods Config's toggle, showing the game's value: a value, never amber, with no Reset, its default in the help line (`SurvivalPage`). Only a cheat or an override is an amber switch (`CheatRow`).
- **A global and a game setting on their lists** (`GlobalsPage`, `GameSettingsPage`) are the value rows with a Reset, in the slot while the value is changed: a list of thousands has no default to tell in each help line.
- Every number is Mods Config's slider: the track for big moves, the arrows at its ends for one step, the value box for the exact value. A list (weather, difficulty) is the choice stepper. There is no separate − value + control for a value.
- Focused (a 2 px `green` ring round the row) is Mods Config's, for the thumbstick moving between rows; the ray needs no focus.
- The row reads the game each frame it is drawn: if the game or another mod changes the value, the control shows it.
- Nothing goes after the name. A change of value has no result in the help line: the row shows it.
