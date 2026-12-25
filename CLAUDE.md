# CLAUDE.md

Cheats and Tools FO4 VR (code name `CheatsToolsFO4VR`) is a C++23 F4SE plugin for Fallout 4 VR, built on the [FO4 Common Framework](external/FO4-CommonFramework/README.md). It is one panel in the world, operated with a controller ray, for cheating, experimenting and testing mods in the running game, without leaving the headset or typing console commands. It is a DLL only, with no game plugin. The same source builds for flat Fallout 4 as Cheats and Tools FO4 (`CheatsToolsFO4`): the panel a window on the screen, operated with the mouse.

## Design and work

- [docs/tickets/](docs/tickets/README.md): the work still to build, one folder per feature with its `spec.md`; how the work is done and the test set.
- [docs/adr/](docs/adr/): the decisions every feature is built on: one action model, operation classes, cheats without a plugin, and what of Cheat Terminal, PALM and other mods is not carried.
- [docs/design/](docs/design/README.md): the purpose, the design principles, the names, how the mod sits beside Mods Config FO4 VR.
- [docs/design/design-system/](docs/design/design-system/README.md): the panel's look (tokens, components, previews), shared with Mods Config FO4 VR's, for the C++ that draws it with Dear ImGui.

Rules that shape the code:

- **One action model** ([ADR 0001](docs/adr/0001-one-action-model.md)). Every operation is a registered action with an id, parameters, a class and a result. The panel's rows, favorites, Recent and devbench all run the same action.
- **Tracked, nothing in the save** ([ADR 0002](docs/adr/0002-operation-classes.md)). Nothing changes until the player acts, and the mod writes nothing of its own to the save. It tracks what it spawned and changed in the session, Reset puts it back, and cheats do not come back after a load unless the player asks. A named save is the full rollback.
- **From the load order.** Lists come from the game data, so DLC and mods show. A curated list ships as data only where the data lacks it.
- **DLL only** ([ADR 0003](docs/adr/0003-cheats-without-a-plugin.md)). A cheat is not a perk: it is built the way the game allows without a plugin, and one that needs a hook gets its VR address verified in the game first.
- **Opened from Mods Config FO4 VR.** The panel opens from Mods Config FO4 VR (its quick-launch entry or the Open button on the mod's page), and on flat by its keys too; the mod's settings are edited there, not in a menu of its own.

## Build and test

Needs `VCPKG_ROOT` set, Visual Studio 2022 or 2026 (x64), CMake 4.2+, and `git submodule update --init --recursive`.

```bash
cmake --preset custom                                     # the local preset, copies the DLL to the game; or default
cmake --build --preset custom-debug                       # or custom-release / custom-tracy / custom-package
ctest --test-dir build -C Debug --output-on-failure       # the unit tests
cmake --preset flat                                       # flat Fallout 4, in build-flat/
cmake --build --preset flat-debug                         # or flat-release / flat-tracy / flat-package
```

- **Presets:** `default` builds VR into `build/` (`release` / `debug` / `tracy` / `package`); `flat` builds flat Fallout 4 (`F4CF_RUNTIME=FLAT`) into `build-flat/`. Both games build the same files; VR-only lines are guarded with `#ifdef ENABLE_FALLOUT_VR`. `tracy` is Release with the Tracy profiler client.
- **Copy to the game:** `CMakeUserPresets.json` (git-ignored, from the framework's `mod-template/CMakeUserPresets.json.template`) defines the `custom` preset. Its `COPY_PLUGIN_BASE_PATH` gets the DLL and PDB in `F4SE/Plugins/`, the changed files of `data/mod/` and the game's `data/mod-vr/` or `data/mod-flat/`, and the texts of `data/strings/` as `Interface/Translations/<NAME>_<language>.txt`. `COPY_PLUGIN_CONFIGURATIONS` limits it to some configurations.
- **Packaging:** the `package_mod` target (the `package` presets) writes a versioned `.7z` to `build/package/`, named from `FRIENDLY_NAME` and `VERSION` in `CMakeLists.txt`.
- **CI:** `.github/workflows/build.yml` builds Release for each game, runs the unit tests and checks the config spec on each push and pull request to `main`; `maintenance.yml` runs pre-commit and commits its fixes back.

### Unit tests

Catch2, in two executables set up in [tests/CMakeLists.txt](tests/CMakeLists.txt) ([the framework's guide](external/FO4-CommonFramework/docs/mod-tests.md)). A plain-std test file and the sources it covers are listed there; the linked tests take every `tests/linked/**/*Tests.cpp` and every source of the mod, so a new one needs no line.

- `tests/<area>/*Tests.cpp`: **plain std** logic, compiled with the sources it covers and no PCH, F4SE or CommonLibF4. The first choice: keep game-independent logic in a plain-std file of its own and test it here.
- `tests/linked/<area>/*Tests.cpp`: code that needs the framework and CommonLibF4, with no game in the process (`REL::NO_GAME`): a test that calls the game crashes, so nodes, forms, the player and OpenVR stay out of reach. Page views are tested against a test host. The panel's tests draw it in ImGui frames (`tests/linked/ui/TestPanel.h`); the render tests (`[.render]`, which `ctest` skips) save `.bmp` files in the build's `tests/render/` (`TestRender.h`).
- The strings are checked too (`TextsFilesTests`, `AreasTests`): every key the code and the config spec show exists in the English file, and every area, page and action has its name.
- A test's CTest name starts with the mod's name and its folder (`CheatsToolsFO4VR: linked: Config: ...`). A test file's name is unique across the folders.

Behavior in the game is checked from a script through the mod's devbench tool, then tried in the headset.

## Code style

- After editing code, run `pre-commit run --files <changed files>`: clang-format for `src/` and `tests/`, Prettier for JSON outside `data/config/`, and the repo's other checks. After cloning, `pre-commit install` once.
- clang-format (`.clang-format`): 180 columns, 4-space indent, CRLF, `T* p`, indented namespaces, braces on their own line for classes, functions and namespaces.
- camelCase variables and functions, PascalCase types; all project code in `namespace cheats_tools`.
- Log with the framework's `logger::trace/debug/info/warn/error`.
- Widely used includes go in the precompiled header [src/PCH.h](src/PCH.h), which does `using namespace f4cf;`.

## Architecture

[src/CheatsToolsFO4.cpp](src/CheatsToolsFO4.cpp) holds the F4SE exports, which forward to the mod class: a `ModBase` subclass (global `g_cheatsToolsFO4`) implementing the framework's lifecycle hooks, each forwarded to every area module:

- `onModLoaded()`: F4SE load; the area modules register the actions, the areas and the devbench tool.
- `onGameLoaded()`: once the game's data is loaded; the texts, the quick launch entry, the load order's indexes told it is (`loadOrderIndexes()`), each module's `onGameDataLoaded`.
- `onGameSessionLoaded()`: on a new game and on every save load; each module's `onSessionLoaded`.
- `onGameSaved()`: in the frame after a save; the run waiting for it ends.
- `onFrameUpdate()`: every frame while the player is loaded. The panel's open path, pending runs and each module's `onEveryFrameUpdate` run always; each module's `onFrameUpdate` only while the mod is in use in the session (`SessionTracker::inUse`: the panel opened or an action run, until a load the mod did not start), so a session that never uses the mod runs next to nothing.

Game code and plain-std code live apart: a folder of `src/` named for a domain (`items/`, `player/`, `actors/`, `world/`, ...) is plain std and unit tested; the game side of an area is under `src/areas/<area>/`, beside the plain-std files only that area uses (the console's, the Items area's `StackRules`), each saying "Plain std" at its top. [tests/CMakeLists.txt](tests/CMakeLists.txt) lists every plain-std source.

| Component | Where | Responsibility |
| --- | --- | --- |
| **Mod class** | [src/CheatsToolsFO4.h](src/CheatsToolsFO4.h) / [.cpp](src/CheatsToolsFO4.cpp) | F4SE entry points, lifecycle, the devbench tool's description |
| **Config** | [src/Config.h](src/Config.h) / [.cpp](src/Config.cpp) | The mod's TOML config through `ConfigBase` (global `g_config`), reloaded live; `[Panel]` read by the framework's `imgui::readPanelSettings` |
| **Actions** | [src/actions/](src/actions/) | Plain std. `ActionRegistry`: every action by id, its parameters checked, run on the game thread, with run listeners, `canFavorite`, `canBeRecent`, `whyNot`, `describe`; a destructive action needs `confirm`; a run the game finishes later answers `Pending` and is polled each frame. `SessionTracker`: the temporary actions that are on and Reset, the spawn registry, the recent runs, whether the mod is in use in the session (`inUse`), and the switches a load turned off, offered on the front page to turn on again (`offered`); and over the framework's `game::heldSettings()` (game settings the mod changed) and `game::saveHolds()` (the cheats' changes on what the game saves), which it puts back and ends at a load. A switch turned on again after a load runs with the parameters it was last turned on with |
| **Areas** | [src/areas/](src/areas/) | One `AreaModule` per area (`src/areas/<area>/<Area>Module`), made by `makeModules` with a `ModuleContext` (registry, tracker, panel): it registers its actions, builds its `panelArea` (pages and rows), makes its page views, gives the front page a section where it owns one (`ToolPanel::addFrontPageView`: the Actors area's Spawned this session, the Developer area's Saves), adds its devbench queries, and gets the lifecycle hooks (`onGameDataLoaded`, `onSearchStarted`, `onSessionLoaded`, `onFrameUpdate`, `onEveryFrameUpdate`). `onSearchStarted` is told once a session, at the panel search's first focus or first query, for what the search finds beside the load order's indexes, whose reads start by themselves then; a page's own index is read as it is first shown, none at the open. Areas in order: Favorites, Items, Player, Navigation, World, Actors, Target, Developer. `GameForms`: the form an action's parameter names; a form's plugin and name, the load order's forms and plugins, and the loaded player are the framework's (`core/game/Forms.h`, `LoadOrder.h`, `PlayerNodes.h`) |
| **Console** | [src/areas/developer/console/](src/areas/developer/console/) | Developer » Console, beside the game's own console. Plain std: `CommandTable` (the game's console commands and script functions, matched as typed), `CommandLine` (the line's last command: its offers and usage line), `FormIndex` (the forms a parameter offers), `CommandHistory`, `ConsoleCommands` (a shortcut's commands, one a line; the game's error lines). Game side: `GameCommands` reads the game's two command tables; `GameFormOffers` builds the form index on a worker at the command line's first edit, never at the panel's open, from the editor-ID map (the framework's `readEditorIds`) and the NPCs, which that map lacks. Its devbench queries: `commands`, `commandLine`, `forms` |
| **Game** | [src/game/](src/game/) | `GamePanel`: the panel in the game on the framework's `imgui::PanelSurface` (open, minimize, Back, close; VR's wrist buttons, flat's window, badge and keys). `EntryPointHook`: the hook cheats' results for the player and devbench's `cheats` (the watches, the chain test), one handler per entry point on the framework's perk entry-point hook (`core/game/PerkEntryPoints`: one detour on `BGSEntryPoint::HandleEntryPoint`, hot patched at its first use, chained with other plugins'; ADR 0003). `ShippedLists`: the shipped lists' Add missing entries and Restore buttons of the config spec, registered with Mods Config |
| **UI** | [src/ui/](src/ui/) | The panel, game-free, on the framework's controls; its shell copied from Mods Config's where the framework lacks it. `ToolPanel` (title bar, area list, front page, page, help line, confirmation; the front page is its own On now and Recent, the session tracker's, then the views the areas add), `Pages.h` (areas, pages, rows, each row drawn as the kind its action is: switch, value row, action row), `ActionRows`, `Rows` and `FavoriteStars` (the star), `EditRow` (a value of any type edited in its row, Reset beside it: the globals, the settings, an item's stats; `TypedRow::draw` draws a list's with its `RowResults`), `NameRow`, `SectionedList` / `SectionedListPane` (the scrolling, folding lists of the load order's things), `FilteredList` (such a list under its filters: the folding heading, the choices with their counts, Options, taking the rows again, the search's count and its matches under other filters), `Theme.h` (the design tokens) |
| **Strings** | [src/strings/](src/strings/) | Every text by key through the framework's `common::Texts`, loaded from `Interface\Translations\<name>_<language>.txt`, which the build writes from [data/strings/CheatsToolsFO4_en.txt](data/strings/CheatsToolsFO4_en.txt) ([translating.md](docs/translating.md)) |
| **Files** | [src/files/](src/files/) | The mod's own files under its config folder: `readModFile` / `writeModFile` (written whole through a `.tmp` renamed over it), `parseToml`, and `ShippedList`: a shipped list's read with its first-run write, its entries walked (`forEachEntry`, `localIdOf`), and the merge, restore and status of every list |
| **Tool** | [src/tool/](src/tool/) | The mod's devbench tool: `actions`, `run`, `reset`, `panel`, `console`, `state`, and the queries the area modules add (`addQuery`), which read their arguments with `QueryArgs` (a plugin, a choice, a form ID: a mistyped one throws, never answered for all), list with its `LimitedList` and answer `notLoaded()` before a game is loaded. A new action needs nothing here |
| **Plain-std domains** | [src/items/](src/items/), [src/player/](src/player/), [src/navigation/](src/navigation/), [src/actors/](src/actors/), [src/effects/](src/effects/), [src/world/](src/world/), [src/debugviews/](src/debugviews/), [src/lists/](src/lists/), [src/settings/](src/settings/), [src/target/](src/target/), [src/pointing/](src/pointing/), [src/records/](src/records/), [src/favorites/](src/favorites/), [src/session/](src/session/), [src/events/](src/events/), [src/changes/](src/changes/), [src/times/](src/times/), [src/search/](src/search/) | The indexes, lists and rules the areas use (item rules: what a record is to the item browser by its plain facts, which the game's scan only reads; item and mod index, perk chart, map markers, the records listed by editor ID (`RecordIndex`: globals, actor values, spells, factions, sounds, idles), the cells of the plugin files (`PluginCells`, with zlib for the deflated records) and their index, NPC index and spawn registry, weathers, quests, leveled lists, globals and game settings with their values' texts and slider ranges, reference selection, the references near the player and what the target bar shows, favorites and checkpoints files, the list of the game's events, when a thing was saved (`SavedTime`, and `TimeTexts` for the date the player reads), search). `FavoritesStore`: the favorites the stars and the Favorites page show, never waiting for the disk: the file read again on a worker as a page is shown, and what `favorites.add` / `favorites.remove` wrote taken as it is, with no read after the write |

### Patterns

- **An action:** registered by its area module, with its class (read-only, temporary, persistent, destructive; [ADR 0002](docs/adr/0002-operation-classes.md)). A temporary action with `isOn` that takes `on` draws as a switch (`actions::isSwitch`); it is made with `actions::switchAction` ([src/actions/Switches.h](src/actions/Switches.h)), which takes what is its own (turning it on or off, whether it is on, why it can't be turned on), and a cheat on the player with `cheatSwitch` over it; the registry refuses a run with what the action's `check` says before its handler, a switch's only as it is turned on, so a handler repeats none of it, and a check answers empty while what it needs is still being read; one with `readValue` as a value row, a temporary one (game speed) in amber while on, any other as an action row. A value is made with `actions::valueAction` ([src/actions/Values.h](src/actions/Values.h)), which takes how it is set and read, why it can't be set now, for the run and the row both, and the range a run takes. Its texts are `action.<id>` and `action.<id>.help`.
- **A row that runs an action:** drawn with its list's `ui::RowResults` (`drawActionRow` / `drawSwitchRow` given the results and the row's help), which keep the row's mark, its result in the help line and the star's line; the view runs the press and gives the run `results.keeper(key)`. A view keeps the last run's result, the panel's own pages and Favorites each row's. The parameters a row gives are `actions::ON_PARAM`, `COUNT_PARAM` and `VALUE_PARAM`; whether a row can run now is `actions::whyNotAsRow`.
- **A page drawn by its own view:** a `PageView` over a host interface (`<Page>Host`), so a linked test gives the host without the game. The module gives a host its `run` with `rowRunner()`, or `valueRunner()` where the row shows the change, and what opens an owner's conditions with `conditionsOpener()` (`AreaModule`). A view that draws an action that can be on names it in its page's `viewActions`, so the area list's dot and On now's place find it as they find a row's (`pageHolds`). A view that lists the load order's things uses `SectionedList`, giving each section the places of its rows' things (`setPlaces`; a row's is `place(section, row)`), and counts its matches for the panel's search; one with filters above the list (From, Type, Options) uses `FilteredList`: it gives its index, its choices and switches for the frame and its list's text keys, and draws only its rows; it keeps each choice's options in a `FilterOptions`, From's made by `pluginOptions`.
- **A page under a page** (`ToolPanel::openChild`): a quest's page, a leveled list's. One opened from another is under it, and Back goes through each, its scroll kept. A view made for each (a list's page) is held by its pending run's result handler (`shared_from_this`), as the page may be closed before the result.
- **A page of values** (Player » Actor values, Developer » Globals): `areas::ValuesView` over a `ValuesPage` (its texts, its choices) and a `ValuesHost` (reading, setting, putting back); an actor's values are `areas::actor_values`, for any actor its `Whose` gives; its effects and spells the same way, `areas::effects` (`EffectsView` over an `EffectsHost`).
- **A page of things to play** (Target » Animations, Developer » Sounds): `areas::playback::PlaybackView` over a `PlaybackPage` and a `PlaybackHost`.
- **What changed** ([src/areas/developer/changes/](src/areas/developer/changes/)): the state as `changes::Facts`, each a kind, a form and a value, read whole at Mark and at Compare; a new kind of thing to compare is a `FactKind`, its read in `readFacts`, and its name and words.
- **An action on the target** (`ActorTargetActions`, `ReferenceTargetActions`, and an actor's own, which go through `PickedActor`: `ActorStateActions`, `FactionActions`, `InventoryActions`; its page pins a `TargetBar`): acts on `areas::target::pickedReference()` ([src/areas/target/](src/areas/target/)), asked at each run and null while nothing is picked, and takes no reference as a parameter. `readTarget` has what the target bar shows and the care the reference needs. The pick is a handle with its form ID, dropped as its reference goes and at a load.
- **A run that points at the world** ([src/areas/pointing/](src/areas/pointing/)): `aim` has the player point and runs what follows with what they pressed, pending until then, the panel out of the way (`GamePanel::setAside`); its action is one that `pends`. A spawn goes through `placeWhere` with `whereParam()` among its parameters, which places at once in front of the player or where they point, by the one choice of the Where row (`drawWhere`) on each page that spawns; it checks its other parameters before. `placeWithPreview` shows the box of what is placed where they point, and the player turns it before the press.
- **What the mod placed** ([src/areas/actors/SessionSpawns.h](src/areas/actors/SessionSpawns.h)): an action that places a reference keeps it with `keepSpawn`, with what is done before it is removed (a settler taken out of its settlement). The front page then lists it, and only that module removes it, from its row, with Remove spawned or as the target.
- **A form's conditions evaluated now** ([src/areas/conditions/](src/areas/conditions/)): an `Owner` (a package, an effect, a perk, a quest) and `readOwnerConditions`, which evaluates its lists through the framework's `checkConditions` against the player, a perk's entry points' Target list against the picked actor; its page is a `ConditionsPageView`, opened under any page that has the owner.
- **The scripts attached to a form** ([src/areas/scripts/](src/areas/scripts/)): `ScriptSections`, a folding section a script with its variables and properties now, read-only and read again each half a second, drawn by a quest's page and Target » Inspect; `scriptsJson` is devbench's.
- **An index of the load order** (items, mods, power armor, NPCs, quests, perks, weathers, cells, leveled lists, globals, the game's settings, ...): an `areas::LoadOrderIndex` ([src/areas/LoadOrderIndex.h](src/areas/LoadOrderIndex.h)), the framework's `common::BackgroundRead` read once on a worker, null before the game's data is loaded, which the mod class says for all of them; made with `InSearch::Yes`, its read starts as the panel's search is about to be used. Its start copies the form arrays it reads on the game thread (`game::FormArrays`), as the game adds to some; the worker's scan asks `LoadOrderScan` for each record's plugin, by its place in the load order, and its editor ID, and one that only lists a type by editor ID is `recordsByEditorId`. Its accessor takes `common::Await`: a view, a row's check or describe and the search never wait, the index null while it is read (the view says "Reading…", the search counts again as it comes); an action's run and a devbench query wait. The map markers stay on the game thread: they read references the game changes.
- **A text:** a line `$key<TAB>text` in [data/strings/CheatsToolsFO4_en.txt](data/strings/CheatsToolsFO4_en.txt); flat's wording `<key>.flat`, a count's `<key>.one` / `<key>.other`. A key the files lack shows as its token. A string literal shaped like a key that is no text is named so it is not one.
- **A shipped list** (kits, shortcuts, NPCs, factions, companions, vendors): a TOML file of the mod's own, its defaults embedded as an `IDR_*` resource and written on the first run, read again as its page is shown. Its reader's header states it once as a `files::ShippedListDef` (file, resource, entries' key), which its read, the merge and the restore go by. A new list: its TOML in `data/config/`, its `IDR_*` in `src/Resources.h` and its line in `cmake/resources.rc.in`, its reader on `files::forEachEntry`, and its def in `areas/ShippedListFiles.h`.
- **A game setting the mod changes:** held in the session tracker's `settings()`, the framework's `game::heldSettings()`, put back when off and at a load; the game does not save it. Developer » Game settings holds the same way any setting the player edits, so a cheat that is on by its setting checks the value held too (`holdsSetting`).
- **A change on something the game saves** (a global, a keyword on an actor, a weapon's or an armor's data, Items » Stats): a [hold](GLOSSARY.md) in the session tracker's `holds()`, the framework's `game::saveHolds()`. The cheat gives how the change is made and taken back (`HoldSteps`, globals' from `HeldGlobals`, a keyword's on an actor from `heldKeywordSteps`); the framework takes it back before a save and makes it again after, and a load ends it. The cheat is on while its hold is, and writes no load or save code of its own.

### Config

[data/config/CheatsToolsFO4.toml](data/config/CheatsToolsFO4.toml) is the shipped config, one for both games: embedded in the DLL (`IDR_CONFIG`) and written on first run to `Documents\My Games\Fallout4VR\Mods_Config\CheatsToolsFO4VR\CheatsToolsFO4VR.toml` (flat: `Fallout4\Mods_Config\CheatsToolsFO4\CheatsToolsFO4.toml`). The mod's kept data (favorites, bookmarks, checkpoints, the shipped lists) go in files of their own in the same folder, not in the config.

- The main section is `[Main]`. `[Debug]` holds the framework's keys ([debug-config.md](external/FO4-CommonFramework/docs/debug-config.md)).
- A key or section one game alone reads starts its comment with "VR only." or "Flat only.".
- To add a value: a member in `Config.h`, a read in `Config::loadConfigInternal()` (`config[SECTION]["key"].value_or(default)`), the key in the shipped file, and its row in the Mods Config spec, its texts `$config.*` tokens of the strings file. Write a float with a decimal point (`1.0`), a string in quotes, and a Windows path in single quotes.
- The file is reloaded on change on the watcher's thread, so `loadConfigInternal()` only reads values. Anything that calls into the engine goes in a `subscribeForConfigChangedEvent` callback or in `onFrameUpdate()`.
- Bump `iVersion` in `[Debug]` when the shipped file changes after a release. Saves go through `saveConfigValue(s)`, which keep the file's comments and layout; a page's option that lasts the session goes through `Config::overrideForSession`.

### Mod data

`data/mod/` is the game `Data` tree both games ship; `data/mod-vr/` and `data/mod-flat/` what only one does. `data/mod-vr/` holds only the framework assets the mod uses (the fingertip sphere, the wrist Restore and Exit icons); a feature that uses another framework asset copies it from `external/FO4-CommonFramework/mod-template/`.

`data/mod/ModsConfigFO4/Config/CheatsToolsFO4/spec.json` is the mod's page in Mods Config, one spec for both games: a part of one game has `"visibleWhen": { "game": "vr" }` or `"flat"`, and a value that differs is `{ "vr": "…", "flat": "…" }`. Every text but `displayName` is a `$config.*` token of the strings file. A key added to, renamed in or removed from the TOML changes its row there with the same default, which pre-commit's `config-spec-check` and `config-spec-check-flat` check ([the config spec guide](https://github.com/ArthurHub/FO4-Mods-Config/blob/main/docs/for-mod-authors/README.md)).

## Framework

The framework is the submodule `external/FO4-CommonFramework`, at or ahead of the version Mods Config FO4 VR builds on, since the two mods share the panel's controls. The panel shell (help line, search, area tree, the panel's host) starts in this mod, copied from Mods Config FO4 VR's where the framework lacks it, with names and structure kept close; it moves to the framework when Mods Config moves onto it. A change to the framework is a framework commit.

The framework's [CLAUDE.md](external/FO4-CommonFramework/CLAUDE.md) maps its subsystems and lists its traps: most bugs come from running code on the wrong thread (the render, config load, OpenVR and devbench threads) or from a lifetime that ends too soon. Read the matching README, under `external/FO4-CommonFramework/`, before using a subsystem:

| Need | Read |
| --- | --- |
| Config values, live reload, overrides, migration | `src/core/config/README.md` |
| Controller input, input suppression, haptics | `src/vr/input/README.md` |
| In-world VR UI: panels and buttons from text and images | `src/vr/vrui/README.md` |
| Dear ImGui content on world-space quads, its themed controls, the VR keyboard | `src/core/imgui/README.md`, `src/core/imgui/controls/README.md` |
| Lines, images and text drawn over the VR view | `src/core/render/README.md` |
| Game state: nodes, skeleton, weapon and menu state, HUD | `src/core/game/README.md` |
| Papyrus: native functions, calling scripts, what a form's scripts hold | `src/core/game/README.md` (Papyrus) |
| Debug draw overlay, the `[Debug]` config keys | `src/vr/debug/README.md`, `docs/debug-config.md` |
| Timing a hot path (`F4CF_PERF_SCOPE`), Tracy | `src/core/perf/README.md` |
| The mod's devbench tool: keep its description and `state` current as actions land | `src/core/devbench/README.md` |
| The mod's page and quick-launch entry in Mods Config FO4 VR | `src/core/modsconfig/README.md` |
| A mod's texts and translations | `src/core/common/README.md` |

## Game addresses

The framework has no addresses of its own: they are FO4-CommonLib's, tagged `// VR: tested`, `checked` or `broken (why)`. Before using an RVA, struct offset or hook target, read the F4VR reference library's guide, `C:\Stuff\GitHub\Mine\Modding-Reference\F4VR\CLAUDE.md`, and cite the source of each address in a code comment. An address from flat Fallout 4 is not valid on VR without a mapping.

## Dependencies

`vcpkg.json` lists them. Its `builtin-baseline` is the framework's, `5cd4931b18d49c77074703cf293a7837ac7506fa`, which CommonLibF4 builds with: keep it, unless CommonLibF4 is verified to build with the new one.

## Agent skills

### Issue tracker

Local markdown tickets under `docs/tickets/<feature>/`, not GitHub Issues. See `docs/agents/issue-tracker.md`.

### Triage labels

The five default roles (`needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`), recorded as a ticket's `Status:` line. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: `docs/adr/` holds the decisions; `GLOSSARY.md` at the repo root holds the design's words. See `docs/agents/domain.md`.
