Cheats and Tools FO4 VR is one panel in the world for changing and testing the running game in Fallout 4 VR, operated with a controller ray; on flat Fallout 4, Cheats and Tools FO4, the same panel is a window on the screen, operated with the mouse. It looks like Mods Config FO4 VR because the two mods sit side by side: the same dark glass, the same phosphor green, Roboto Medium, 48 px targets and drawn icons. Its layout, though, is built around what this mod does. You pick an area, act on a row or on the thing the ray picked, see what each action did, and put changes back with Reset. These rules are for the C++ that draws it with Dear ImGui on a CommonFramework panel. The previews recreate the ImGui output at 1 layout pixel to 1 CSS pixel.

The source of the components is the mod's design docs (`docs/design`, `docs/adr` and `docs/tickets`). The tokens, type and icon style are Mods Config FO4 VR's design system, copied with this mod's meaning for each color.

## What is shared and what is not

| Shared with Mods Config FO4 VR | This mod's own |
| --- | --- |
| Colors and their contrast checks, the glass, the type sizes, spacing, radii, borders | What amber and accent mean (Color) |
| The interaction states: idle, hover, focused, active, selected, disabled | No Save: every change takes effect as it is made |
| Buttons, toggle, slider, stepper, search field, text field, section heading, dialog; the help line, with a button's result first and its info mark | The front page, the area list; Favorites and Checkpoints |
| Drawn icons at 24 px with 2.5 px strokes; nothing moves; no motion | Cheat, value and action rows; what Reset does, in each row's help |
| The panel shell and its size, 24 x 15 vrui units | The target bar, the item browser, the inspection |

The `mc-` classes in `components/bundle.css` are Mods Config's preview style, copied unchanged. The `ct-` classes at its end are this mod's components. When Mods Config's look changes, copy its colors and `mc-` rules here again.

## Principles

- **One hue, as Mods Config.** Draw text, borders, fills and focus in `green`, at full value or as a tint. The other hues each carry one meaning: `amber` for what the mod changed, `red` for destructive and failed, `accent` for what the ray picked.
- **Immediate.** A change takes effect as it is made, while the game runs. There is no Save, and no pending state. A row always shows the game's current value, not a copy of it.
- **Visible.** Every action says what it did in the help line, with the info mark on its row until it is read. What the mod has on is listed on the front page, where the panel opens; Minimize keeps the panel at hand while testing.
- **Amber means "Reset turns this off".** A cheat or an override that is on is drawn in amber, with the dot after the name. A value is not: if the player set it, they want it, and the slider is the way back, with the game's default in the help line. A stat of an item the mod holds changed (`ItemStatsPage`) is amber as an override is, the value from before in a tag. Nothing else is amber except a warning's hollow triangle, as in Mods Config.
- **Say what Reset does, where the player acts.** Every row's help line ends with what Reset does to it, or what keeps it: "Reset turns it off.", "It stays in the save: Reset does not take it back.", or for a game setting "A load puts it back." The ray is on the row whenever it is pressed, so the sentence is always in view. Headings group by topic and carry no tag. A destructive action asks first and says what cannot be undone.
- **A named save is the way back.** Reset turns off what the mod holds on in this session. Everything else (a value, a persistent or destructive action) is set back by hand or undone by loading a named save made from the panel beforehand, a checkpoint. The front page shows both ways back.
- **Point at it.** Whatever acts on a thing in the world acts on the target bar's pick, outlined in `accent` in the panel and in the world.
- **Nothing moves.** The help line, the control column and each row's slot keep their place whether in use or not. A button that cannot act is disabled, not hidden.
- **Rows say state, the help line explains.** After a row's name go only marks and tags: the amber dot, the info mark, the warning triangles, and a state tag (`Not discovered`, `Not visited`, `Dead`). Defaults, maximums, counts, plugins, requirements and why a row is disabled go in the help line, as Mods Config has it. One exception: a list sorted by when its rows were made shows each row's short date and time, muted, beside its button (`ct-when`, Checkpoints' saves).
- **Tables are the exception.** A read-only property table (the inspection) puts a short note after a value ("created in game", "exterior -3, -2"): it is read, not operated, and is denser than rows on purpose.
- **Big enough for a ray.** Every pressable thing is at least `control-height` (48 px, one vrui unit) tall. Read-only lines (an inspection) may be `prop-row` (32 px).

## Scale

As Mods Config FO4 VR. A `UIImGuiPanel` gets 48 px per vrui unit, so the panel at 24 x 15 units, its smallest, is `panel-width` x `panel-height`, 1152 x 720 px, the size the previews are drawn at. VR opens it at 28 x 18 units (1344 x 864 px) by default, the config's `fPanelWidth` and `fPanelHeight`: a larger panel shows more of a page at the same text size. Set `setFontSizePixels` to the `t-body` size, 21, keep `setSupersample` at 1.5, and set `TouchExtraPadding` to `space-1` on each side. The panel's controls are CommonFramework's, and the shell copies Mods Config FO4 VR's, so the sizes are the same.

## Color

Checked with a white sky behind the glass, the worst case. These are Mods Config's values: the colors are unchanged, only their meaning is this mod's.

| Text | On `glass` | On `hover` | On `pressed` | Here it means |
| --- | --- | --- | --- | --- |
| `green` | 9.0:1 | 6.8:1 | 5.6:1 | All primary text, every value the game reports, a favorite's star |
| `green-muted` | 8.3:1 | 6.3:1 | 5.2:1 | Page help, counts, plugins and form IDs, the result's consequence |
| `amber` | 7.7:1 | 5.8:1 | 4.8:1 | On by the mod: a cheat or an override that is on |
| `red` | 6.0:1 | 4.5:1 | never | A destructive action, a failed or refused action and its reason |
| `accent` | 7.4:1 | 5.6:1 | 4.6:1 | The picked target: the target bar and the outline in the world |
| `on-amber` on `amber` | 11:1 | | | The On cell of a cheat that is on |
| `on-green` on `green` | 13:1 | | | The selected area, a dropdown's current option, a primary button |

- Tint with green, never gray: `plate` for fixed regions (the area list, the target bar), `track` for the empty part of a control, `hover` under the ray, `pressed` while the trigger is held.
- Outline controls in `frame-border` (3.7:1); section rules in `rule`, which is decorative.
- A changed row is never told by color alone: it has the amber dot after its name, and a cheat's cell says On.

## Operation classes

Every row belongs to one of the four classes of Features. The class decides the row's marks, what its slot holds and what Reset does.

| Class | Rows | While changed | The slot | Reset |
| --- | --- | --- | --- | --- |
| Read-only | An inspection, actor values read | Nothing changes | None | Nothing |
| Temporary | God mode, AI frozen, a debug view; an override (holding the weather, freezing the time of day) | Amber dot; the On cell amber; listed on the front page. A load starts with it off | Favorite star | Turns it off; an override is released, and the game chooses its own again |
| Persistent | Add items, add a perk, complete or fail a quest objective, bring a companion; every value and setting (movement speed, carry weight, timescale, SPECIAL, level) | No amber: the result says what changed, a value shows it. A value's help line has the game's default | Favorite star, or nothing for a value | Nothing |
| Destructive | Delete a reference, set a quest stage, start, stop, complete or reset a quest, load a checkpoint, remove every item | The button in `red`; a confirmation first, but where the action runs at once (remove every item, load a checkpoint) | None | Nothing; the dialog or the help line says so |

- The help line says a row's class in words; a switch's state shows it once on (the amber dot, the amber On cell). Sections group by topic, and may mix classes.
- A game setting set as a value (jump height) is not saved by the game: the mod puts back the game's value when a save loads, and the help line says so. It has no amber and no Reset, as any value.
- What the mod tracks (cheats that are on, the game settings it changed, the spawn registry, the recent actions) lasts for the session: until a save loads or the game quits. The mod writes nothing of its own to the save. After a load, nothing is amber.
- A checkpoint loaded from the panel keeps the cheats and debug views on: the player asked for that load.
- A value is saved by the game, so it outlives the session. Its help line has the game's default where one is known ("(Default: 20)"): the cue that it was left changed, and the number to set it back to.
- Refused: references the mod did not create, quest-critical actors, persistent references, unloaded objects and base-record edits get extra care. An action that would be unsafe is disabled on the target, and the target bar says why.

## Type

As Mods Config: one face, Roboto Medium, the font the framework embeds, in three sizes pushed around the call: `t-title` (26 px), `t-body` (21 px), `t-detail` (18 px). Nothing smaller than `t-detail`. Roboto has `×`, `°`, `±`, `•`, `›`, `»` and `…`, but no arrows, check marks, stars or triangles: draw those (Iconography). Use `×` for counts and multipliers: "25 × Stimpak", "2.00×". Write the panel's title and the wrist titles in capitals, and everything else in sentence case. Write names from the game data exactly as the game gives them.

## States

Mods Config's states: idle, hover, focused, active, selected and disabled, drawn the same way. This mod has no pending or invalid state. In their place:

| State | When | How it looks |
| --- | --- | --- |
| On | A cheat or an override is on | Amber dot after the name; the On cell in `amber` |
| Picked | The ray picked a reference | The target bar outlined in `accent`, and the reference outlined in `accent` in the world |
| Refused | The action would be unsafe on the target | The row disabled; the target bar's hollow amber triangle and the reason. Run from Favorites or the front page: the hollow triangle after the name, and the reason in the help line in `amber` |
| Failed | The game refused or the record is missing | The filled `red` triangle after the name until the row runs again; the help line in `red` with the reason |
| Running | An action has not returned yet | Its button pressed with the `glow` outline, the turning arc and "Running"; a press does nothing |
| Result to read | An action gave a result the player has not seen | The info mark after the name, a 2 px `green` circle with an `i`, until the ray has been on the row; the result first in the help line |

## ImGui style

Mods Config's `ImGuiStyle` and `ImGuiCol_` tables apply unchanged. The framework's default `imgui::Theme` is this system's tokens, and the panel is drawn in it; `src/ui/Theme.h` keeps the tokens the drawing code reads, by hand from `tokens.json`. The one size that differs is `nav-width` (288 px, 6 units, set by the config's `fAreaListWidth`), the glass is as opaque as the config's `iBackgroundOpacity` (225 by default, where Mods Config's is 217), and the new sizes are `toggle-cell`, `prop-row`, `prop-key-width` and `prop-key-wide`.

## Layout

- **Panel** (`ToolPanel`): the title bar (`titlebar-height`) with the breadcrumbs, Settings, Minimize and Close (no `?`: no Help page); then the area list (`nav-width`), with the search as its header, and the content pane side by side with a `space-4` gap; then the help line (`footer-height`).
- **Breadcrumbs**: `CHEATS & TOOLS » <area> » <page>` in `t-title`, as Mods Config's: the last crumb `green`, the others `green-muted` and pressable. Favorites, the one area with one page, has no page crumb. A page under a page adds its name as a fourth crumb.
- **Front page** (`FrontPage`): where the panel opens, every time. The first breadcrumb opens it from any page. It lists what is on, each with Turn off, the last three actions, each with its own button, what was spawned, each spawn with Remove, and the named saves with Save and Load.
- **Back** goes from a page under a page to the page it is under, from a page to its area's first page, from there to the front page, and from the front page closes the panel.
- **A page under a page** (`QuestPage`, `LeveledListsPage`): where a list's entry has more than one row can hold (a quest's stages, objectives and lifecycle), its row's **Open** opens a page of its own, a level down. The area list keeps the list's page selected. Only where a dropdown at the top of one page would not do: the Mods page picks its item from a short list (`ModsPage`), a quest is one of hundreds. A page under a page may open another (a leveled list in a leveled list, `LeveledListsPage`): the crumbs show the last one only, and Back goes through each.
- **Area list** (`AreaNav`): Favorites, then the areas in the order a test session uses them: Items, Player, Navigation, World, Actors, Target, Developer. Each area has pages, as Mods Config's tree has a mod's pages: selecting an area expands it and opens its first page, and the open page is the solid `green` row ending in the 10 px tip. Favorites is the one area with one page, with no arrow: a page that stands alone goes under the area it fits (World » Quests, Target » Inspect, Developer » Checkpoints). A row where the mod changed something shows the amber dot. An area or page not built yet is left out, not disabled. About ten rows fit; past that the list scrolls. The pages are listed in `AreaNav`.
- **Search** (`SearchPage`, `SearchField`): the one search of the panel, the area list's header, as Mods Config's tree. It finds the name of every row and the entries of every list: actions, values, items, NPCs, map markers, perks, weathers, quests (by name, editor ID or form ID). While there is a query, the area list keeps only the pages with a match, each with how many, and the open page shows only its rows that match, its crumb saying `(filtered)`. A page has no search field of its own.
- **Favorites, Recent, Checkpoints** (`FavoritesPage`, `FrontPage`, `CheckpointsPage`): every action is one registered action with its parameters, so a favorite, a row of the front page's Recent and a page's row all run the same action. An action on a target keeps no target: from Favorites or Recent, it acts on what is picked now. The mod keeps the last three actions, not a history.
- **Content pane**: sections of rows (the page's help is the help line's as the ray is on its name in the area list, not drawn above its rows), which scroll with the thumbstick behind a `scrollbar-size` position bar. A page that acts on a picked thing has the target bar pinned above its rows.
- **Folding** (`SectionHeader`): on a list page, the filters sit under a folding heading that sums them up, open by default, and the list's sections fold when there is more than one, each with its count. Player » Cheats folds its sections too, as its cheats are many; other settings pages keep plain headings.
- **Browser pages** (items, NPCs, map markers), whose whole pane is the list: its filters as standard dropdown rows, From (`SourcePicker`) and Type, at its top with a `rule` under them, scrolling with it as the whole page does; how many there are is in their help line. A list with no filter (the perks, the weathers) is one list in folding sections, each with its count, the sections its own kinds; on the weathers, under the page's plain Weather section. No cells or tabs: every choice from a list is a dropdown or Mods Config's choice stepper (the NPCs' disposition). The rows are the same `ActionRow`s as every page: the name, the amount slider with its button, the star in the slot. The area list's search filters them too.
- **Text** (a search, a name, a console command) is typed on the framework keyboard, or the real one while the game window has focus. The keyboard is CommonFramework's and is not designed here.
- **Rows**: the name `space-3` inside the row's frame, with the amber dot after it while changed, then the `control-width` control column: the control right-aligned, then the 48 px slot. The slot holds the favorite star (a cheat, an action); a value's slot is empty, but for the Reset of a changed global or game setting. The slot is always reserved, so controls line up.
- **Help line** (`HelpLine`): Mods Config's help line, `footer-height`, at the foot of every page, the front page's too. "Name: help" for the row under the ray, its result first; the last result when the ray is off the rows. No buttons: Turn off and the recent actions are on the front page.
- **Empty** (`EmptyStates`): a page with nothing to show keeps its rows and sections; a row that cannot act is disabled and says why in its name, and an empty section has one line in `green-muted`.
- **Naming a save or a place**: a row named for what it does ("Save here", "Bookmark here"), a Name field, and **Save**. Left empty, a bookmark's name is the place, the date and the time; a save's is the place alone, its date shown beside its button.
- **No two-line rows.** Every row is one line; what it has beyond its name and control is in the help line.
- **Opening**: in VR only from Mods Config: the mod's quick launch entry, or the **Open** button under About on the mod's own Mods Config page, each closing Mods Config and opening the panel on the front page. No binding or holotape. On flat, the open key opens and closes it too (none at first).
- **Minimized**: the panel is hidden and keeps the open page; Restore brings it back there. On flat it is a badge at the top right of the screen that says how to restore it, and the minimize key (Shift+Insert) minimizes and restores it. The wrist keeps the Restore and Exit buttons, as Mods Config's. Close forgets the page: the next open is the front page.
- **Go minimizes.** An action that moves the player (a map marker, a bookmark, a test cell) or loads a checkpoint minimizes the panel before the move, and its loading screen leaves a minimized panel as it is: Restore brings it back on the same page, to go on to the next place.
- **A filter is a dropdown, an option is a stepper.** A filter above a list (From, Type, a map marker's Filter) is a standard dropdown row: it picks from data that can be long, each option with its count. An option of one action (Spawn as, the difficulty) is Mods Config's choice stepper: a few fixed choices, stepped through.
- Open dropdowns, the nearby list and the dialog inside the panel. The ray never has to leave it.

## Flat Fallout 4

VR leads the design; flat draws the same panel, rows and help line as a window on the screen (`ToolPanel`), 0.7 x 0.75 of it at first, moved and resized with the mouse and kept by the config, with its text sized 0.6 to 1.6. The mouse takes the ray's place, a gamepad's right stick the mouse's; B is Back. Dragging the gap beside the area list sets its width. Minimized, the panel is a badge at the top right of the screen that says how to restore it. It opens from Mods Config as in VR, and from an open key (none at first); Shift+Insert minimizes and restores it. A string whose VR words name the ray or the headset has a flat wording of its own. The debug views draw in VR only: on flat their rows are disabled, saying why (`DebugViewsPage`).

## Iconography

No icon font. Draw every icon at 24 px in a 48 px button, with 2.5 px strokes, in the label's color, as Mods Config does. Its icons are used as they are (Reset, Discard, minus, plus, Minimize, Close, the arrows, the warning triangles, search). This mod adds:

- **Favorite**: a five-point star, an outline in `green-muted`, filled `green` when the row is a favorite.
- **Target**: a crosshair, a 6.5 px ring and four ticks, in `accent`, or in `green-muted` with nothing picked.
- **Nearby**: three lines with a square before each, which opens the list of nearby references for what the ray cannot hit.
- **Result to read**: Mods Config's info mark, a 2 px `green` circle 17 px across with an `i`, 20 px, after a row's name and before its result in the help line. A failed result has the filled `red` warning triangle, and a refused one the hollow `amber` triangle.
- **Running**: Mods Config's turning arc, three quarters of a circle, 18 px, before "Running".
- The changed mark: Mods Config's 10 px `amber` dot.

## Words

- Write plain, literal sentences. No exclamation marks, no jokes, no "please". No console words in a common operation: "Spawn", not "placeatme"; "Raider Waster", not its editor ID.
- Name each action by its verb, on its button: **Add**, **Spawn**, **Go**, **Remove**, **Delete**, **Set stage**, **Load**, **Run**, **Refill**, **Restore**. With an amount, the button says it: "Add 25"; its slider has no value box of its own (`ActionRow`). A weather is applied with **Set**; holding it and blending in are switches on the Weather page.
- An action run again, from Favorites or Recent, has its own button ("Spawn 5"), never "Rerun", "Repeat" or "Redo". **Release**, for giving an override back to the game. **Bring** moves an actor (a companion, a vendor) in front of you; **Go** moves you. **Back** is only the panel's: from a page to the page above it. No action is named Back.
- Every string the panel shows goes through one lookup, the framework's: `Interface\Translations\CheatsToolsFO4VR_<language>.txt` (`CheatsToolsFO4_` on flat) translates the panel, its quick launch entry and the mod's Mods Config page, in Mods Config's menu language and again as the player picks another. Flat's own wording is a `.flat` key beside the VR one (the mouse, not the ray). Names from the game data come from the game, in its own language.
- A result says what happened, then what follows: "Added 25 × Stimpak. 31 in the inventory." "Spawned 5 × Raider Waster in front of you, as foes. The front page lists them, with Remove." A failure or a refusal starts with "Not" and the verb: "Not killed: Preston Garvey is quest-critical." In the help line the row's name comes first, so the result does not repeat it: "Stimpak: Added 25. 31 in the inventory."
- A row's help says what it does, then what it has that the row does not show, then the default in brackets, as Mods Config: "Timescale: How much faster game time runs than real time. It stays in the save. (Default: 20)"
- **Reset** turns off what the mod holds on. It is never "Undo": Reset does not undo a persistent or destructive action, and the words must not suggest it does.
- The help line's last sentence says what Reset does: "Reset turns it off." "Reset releases it." "It stays in the save." "A load puts it back." for a game setting. A read-only row has none.
- A confirmation names its verb on its button and says what cannot be undone: "Reset does not bring it back." It offers no save: a checkpoint made beforehand is the way back.
- Counts use the number and the noun: "1 in the inventory", "6 spawned".
- Numbers are plain digits, with no separator for thousands: "9812", "18204", "Add 10000". The same in every language.

## Motion and haptics

- Change state on the frame it happens. No fades, slides or easing, as Mods Config.
- A light pulse when a control engages, a distinct one when an action succeeds, and an error pulse when it fails or is refused. None for hover or small slider steps.

## Pages

Every page built has a component:

| Feature | Pages |
| --- | --- |
| Foundation | `ToolPanel`, `AreaNav`, `SearchField`, `SearchPage`, `HelpLine`, `FrontPage`, `EmptyStates`; the mod's settings live in Mods Config FO4 VR's own design system |
| Console | `ConsolePage` |
| Item browser | `ItemBrowser`, `SourcePicker`, `BulkAddsPage`, `ConfirmDialog` |
| Player | `CheatsPage`, `CharacterPage`, `PerksPage`, `ActorValuesPage` |
| Teleport | `MapMarkersPage`, `BookmarksPage`, `CellsPage`, `TestCellsPage` |
| NPCs | `NpcSpawnPage`; the spawns on the front page (`FrontPage`) |
| World | `TimePage`, `WeatherPage`, `DifficultyPage` |
| Workflow | `FavoritesPage`; Recent on `FrontPage` |
| Mods and legendary | `ModsPage`, `ItemStatsPage`, `PowerArmorPage`, `KitsPage`; a placed frame on `FrontPage` |
| Checkpoints | `CheckpointsPage`; the Saves section of `FrontPage` |
| Entry-point cheats | `CheatsPage`: the entry-point cheats, the four sections with Common first, folding |
| Debug views | `DebugViewsPage`, `DamagePage` |
| Quest browser | `QuestsPage`, `QuestPage`; setting a stage as `ConfirmDialog`'s example |
| Cheat Terminal's remainder: the player | `CheatsPage`: No survival needs, No time on fast travel; `CharacterPage`: Chances; `ReputationPage` |
| Survival | `SurvivalPage` |
| World toggles | `TogglesPage` |
| Placing objects | `ObjectsPage` |
| Conditions | `ConditionsPage`; a quest's on `QuestPage` |
| Game events | `EventsPage` |
| What changed since a mark | `ChangesPage` |
| Sounds and animations | `SoundsPage` |
| Workshops | `WorkshopsPage`; settlers and workbenches on `FrontPage` |
| Companions and vendors | `CompanionsPage`, `VendorsPage` |
| Target | `NearbyPage`, `TargetActionsPage`, `ActorPage`, `FactionsPage`, `InventoryPage`, `EffectsPage` (the player's too), `SoundsPage` for the animations, `InspectList`, `TargetBar`; Actor values is `ActorValuesPage` |
| Leveled lists | `LeveledListsPage` |
| Globals and settings | `GlobalsPage`, `GameSettingsPage` |

## What this system does not have yet

- In [tickets](../../tickets/README.md): the effects and spells pages (effects-and-spells), What changed (what-changed), animations and sounds (animations-and-sounds).
