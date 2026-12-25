#include "DeveloperModule.h"

#include "Config.h"
#include "SessionActions.h"
#include "SnapshotActions.h"
#include "areas/conditions/ConditionsPageView.h"
#include "areas/player/PerkActions.h"
#include "changes/ChangesActions.h"
#include "console/ConsoleActions.h"
#include "console/GameCommands.h"
#include "console/GameConsole.h"
#include "console/GameFormOffers.h"
#include "core/game/Console.h"
#include "core/game/PlayerNodes.h"
#include "core/game/SavedGames.h"
#include "debugviews/DebugViewsActions.h"
#include "debugviews/DebugViewsQueries.h"
#include "debugviews/HitReadout.h"
#include "events/EventsActions.h"
#include "lists/LeveledLists.h"
#include "lists/ListActions.h"
#include "lists/ListPageView.h"
#include "session/CheckpointsFile.h"
#include "session/Snapshot.h"
#include "settings/GameValues.h"
#include "sounds/SoundActions.h"
#include "tool/DevBenchTool.h"
#include "tool/QueryArgs.h"

#ifdef ENABLE_FALLOUT_VR
#include "vr/imgui/ImGuiKeyboard.h"
#endif

namespace cheats_tools::areas::developer
{
    /**
     * Registers the area's actions, and makes the Console page's view over the game's console, its history and shortcuts
     * in files of the mod's folder, the Checkpoints page's over the checkpoints file and the saves folder, the Leveled
     * lists, Globals and Game settings pages', and the front page's Saves over the checkpoints, which it gives the panel.
     */
    DeveloperModule::DeveloperModule(const ModuleContext& context)
        : AreaModule(context)
    {
        registerSessionActions(context.registry, context.tracker, modFolder() / session::CHECKPOINTS_FILE);
        registerSnapshotAction(context.registry, context.tracker, modFolder() / session::SNAPSHOTS_FOLDER);
        console::registerConsoleActions(context.registry, modFolder() / console::SHORTCUTS_FILE);
        debugviews::registerDebugViewsActions(context.registry);
        debugviews::registerHitReadout(context.registry);
        events::registerEventsActions(context.registry);
        changes::registerChangesActions(context.registry);
        lists::registerListActions(context.registry);
        settings::registerValueActions(context.registry, context.tracker.settings());
        sounds::registerSoundActions(context.registry);
        _listsView = std::make_shared<lists::ListsView>(lists::ListsHost{ .index = []() -> const cheats_tools::lists::LeveledIndex* {
                                                                             return lists::leveledIndex(common::Await::No);
                                                                         },
            .open =
                [this](const std::uint32_t formId) {
                    openList(formId);
                } });
        const auto runValue = [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
            _context.panel.runValue(actionId, params, std::move(onResult));
        };
        _globalsView = std::make_shared<ValuesView>(settings::globalsPage(),
            ValuesHost{ .index =
                            [] {
                                return settings::globalIndex(common::Await::No);
                            },
                .value = settings::globalValue,
                .start = settings::globalStart,
                .help = settings::globalHelp,
                .run = runValue });
        _settingsView = std::make_shared<settings::SettingsView>(settings::SettingsHost{ .index =
                                                                                             [] {
                                                                                                 return settings::settingIndex(common::Await::No);
                                                                                             },
            .value = settings::settingValue,
            .start = settings::settingStart,
            .run = runValue });
        _conditionsView = std::make_shared<conditions::ConditionsView>(conditions::ConditionsHost{ .active =
                                                                                                       [] {
                                                                                                           const auto player = f4cf::game::getLoadedPlayer();
                                                                                                           return player ? conditions::packageAndEffects(*player)
                                                                                                                         : std::vector<conditions::NamedOwner>{};
                                                                                                       },
            .chart =
                [] {
                    return player::perkChart(common::Await::No);
                },
            .read = conditions::readOwnerConditions,
            .open =
                [this](const conditions::Owner& owner, const std::string& name) {
                    _context.panel.openChild(std::make_shared<conditions::ConditionsPageView>(conditions::readOwnerConditions, owner), name);
                } });
        _consoleView = std::make_shared<console::ConsoleView>(console::ConsoleViewHost{ .startCapture =
                                                                                            [] {
                                                                                                return f4cf::game::console::startCapture();
                                                                                            },
            .selectedReference =
                [] {
                    return console::selectedReference();
                },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                },
            .lines = &f4cf::game::console::lines(),
            .historyFile = modFolder() / "ConsoleHistory.txt",
            .shortcutsFile = modFolder() / console::SHORTCUTS_FILE,
            .commands = console::gameCommands,
            .endSearch =
                [this] {
                    _context.panel.setSearchQuery({});
                },
            .forms = console::gameFormOffers,
            .formsRead = console::formsRead });
        const CheckpointsHost checkpoints{ .read = readCheckpointsFile,
            .playerId = f4cf::game::getPlayerId,
            .saves = f4cf::game::getSaveFiles,
            .run = [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                _context.panel.runRow(actionId, params, std::move(onResult));
            } };
        _checkpointsView = std::make_shared<CheckpointsView>(checkpoints);
        _savesView = std::make_shared<SavesView>(checkpoints, [this] {
            _context.panel.openPageById("developer", "checkpoints");
        });
        context.panel.addFrontPageView(_savesView);
        _damageView = std::make_shared<debugviews::DamageView>(debugviews::DamageHost{ .on =
                                                                                           [&registry = context.registry](const std::string& id) {
                                                                                               const auto action = registry.find(id);
                                                                                               return action && action->isOn();
                                                                                           },
            .hits =
                [] {
                    std::vector<debugviews::HitLine> lines;
                    for (const auto& hit : debugviews::lastHits()) {
                        lines.push_back({ .who = debugviews::hitWho(hit), .damage = debugviews::hitDamage(hit), .detail = debugviews::hitDetail(hit) });
                    }
                    return lines;
                },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                } });
        _eventsView = std::make_shared<events::EventsView>(events::EventsHost{ .on =
                                                                                   [&registry = context.registry] {
                                                                                       return registry.find(events::WATCH)->isOn();
                                                                                   },
            .watches = events::watchesGroup,
            .setWatches = events::setWatchesGroup,
            .targetOnly = events::watchesTargetOnly,
            .setTargetOnly = events::setWatchesTargetOnly,
            .lines = events::eventLines,
            .timeText = events::timeText,
            .lineHelp = events::lineHelp,
            .clear = events::clearEvents,
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                } });
        _soundsView = std::make_shared<playback::PlaybackView>(sounds::soundsPage(),
            sounds::soundsHost([this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                _context.panel.runRow(actionId, params, std::move(onResult));
            }));
        _changesView =
            std::make_shared<changes::ChangesView>(changes::changesHost([this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                _context.panel.runRow(actionId, params, std::move(onResult));
            }));
    }

    /**
     * devbench's `checkpoints`: the checkpoints file as the panel's list sees it; and the debug views' and the game's
     * commands' queries.
     */
    void DeveloperModule::addQueries(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "checkpoints",
            .summary = "checkpoints lists the named saves made with run session.save, one loaded with run session.load and its save, or deleted with run session.deleteCheckpoint "
                       "and its save and confirm",
            .description =
                "the checkpoints of Checkpoints.toml, in the file's order: playerId (the loaded character's), listed (how many its list "
                "shows), error where the file is not TOML, skipped for entries left out, and checkpoints, each its name, playerId, character, "
                "place, gameTime, saved (local time), save (its file's name, \"Combat test (_8B197FC5)\", which session.load and session.deleteCheckpoint take), onDisk (its "
                "save is in the saves folder) "
                "and listed (its place in the character's list, newest first, null where it is not shown)",
            .arguments = nlohmann::json::object(),
            .handler = [](const nlohmann::json&) {
                return readCheckpointsJson();
            } });
        tool.addQuery({ .name = "lists",
            .summary = "lists lists the load order's leveled item and NPC lists, and reads one with its entries, rolled with run developer.rollList and developer.spawnList",
            .description = "the leveled lists, as Developer » Leveled lists finds them: total, items and npcs (how many the plugin has of each), plugins (how many have "
                           "lists) and lists (at most limit, by editor ID), each its formId, editorId, plugin, localId and kind; with form, list: that list as the game has "
                           "it now, null where it is none: chanceNone (percent) with chanceGlobal (the global that sets it, empty for none), allLevels, eachInCount and "
                           "useAll (its flags), and entries from the lowest level, each its formId, name, level, count, chanceNone, byScript (a script added it in "
                           "this save) and list (it is a leveled list itself)",
            .arguments = { { "query", { { "type", "string" }, { "description", "lists: a search, as the page's: words of the editor ID, or a form ID" } } },
                { "plugin", { { "type", "string" }, { "description", "lists: a plugin's file name, all at first" } } },
                { "type", { { "type", "string" }, { "description", "lists: items or npcs, both at first" } } },
                { "form", { { "type", "string" }, { "description", "lists: a list's form ID, hex, to read it" } } },
                { "open", { { "type", "boolean" }, { "description", "lists: with form, true opens that list's page in the panel, as its Open does, under the page shown" } } } },
            .handler = [this](const nlohmann::json& args) {
                if (const auto form = tool::textArg(args, "form", ""); !form.empty() && tool::flagArg(args, "open")) {
                    return nlohmann::json{ { "opened", openList(static_cast<std::uint32_t>(std::stoul(form, nullptr, 16))) } };
                }
                return lists::readLists(args);
            } });
        tool.addQuery({ .name = "conditions",
            .summary = "conditions reads whether the conditions of the player's AI package, an effect on them, a perk or a quest hold now",
            .description =
                "the conditions of Developer » Conditions, evaluated now against the player: with no of, owners, the player's AI package and the effects on them that have "
                "conditions, each its of, form, effect, name, detail, result and, for an effect, gameStatus (what the game itself found last: 0 false, 1 true, -1 "
                "not asked); with of and form, conditions: name, plugin, formId, result (null for a quest) and groups, each its list (package, effectItem, magicEffect, perkRank, "
                "dialogue, story, node), part, level (a perk's rank's) with levelReached, result, and lines, each its text, on (what it is asked of), orNext (tied to the "
                "next by or), result (True, False, Not evaluated) and needs (why it was not); null for one that is gone",
            .arguments = { { "of", { { "type", "string" }, { "description", "conditions: package, effect, perk (its first rank), quest or idle; none lists the player's" } } },
                { "form", { { "type", "string" }, { "description", "conditions: the form's ID in hex; for package, the actor's reference that runs it, the player by default" } } },
                { "effect", { { "type", "integer" }, { "description", "conditions: an effect's number, as the list has it" } } } },
            .handler = conditions::readConditionsQuery });
        settings::addValueQueries(tool);
        debugviews::addDebugViewsQuery(tool);
        events::addEventsQuery(tool);
        changes::addChangesQuery(tool);
        tool.addQuery({ .name = "sounds",
            .summary = "sounds lists the load order's sounds, one played with run developer.playSound (sound, atTarget) and stopped with run developer.stopSound",
            .description =
                "the load order's sound descriptors, as Developer » Sounds lists them: playing (the name of the one that plays, null for none), all, total (how many the "
                "query finds) and sounds (at most limit), each its formId, editorId, plugin, localId and loop (it plays until it is stopped)",
            .arguments = { { "query", { { "type", "string" }, { "description", "sounds: a search, as the page's: words of the editor ID, or a form ID" } } } },
            .handler = sounds::readSounds });
        console::addCommandsQuery(tool);
        console::addFormsQuery(tool);
        tool.addQuery({ .name = "commandLine",
            .summary = "commandLine reads the Console page's command line, its usage line and offers, and types into it",
            .description = "the Console page's command line as the page has it: text, edited (its text input is edited), keyboardOpen (VR: the "
                           "framework's keyboard is shown), usage (the command the usage line shows, the name typed where the game has none, empty "
                           "for its hint), found (the game's commands the panel's search found, at most limit, best first), foundTotal and "
                           "foundPointed (the found command the ray is on, null for none), pointed "
                           "(the text of the offer the ray is on, null for none), keeps (what Keep keeps: the line, or with "
                           "an empty line the last command run; empty for nothing), total (how many offers) and offers (at "
                           "most limit, each its kind, recent, command or form (what a parameter takes: a form, an actor value, an axis, a "
                           "reference; with its name, editorId and plugin where it has them), and text, what a press puts on the line, which is "
                           "its row's target, offer:<text>). A parameter's forms come once the game's are read, on a worker from the line's "
                           "first edit (forms: ready). text puts it on the line and edits it, as if typed, the edit starting as the Console "
                           "page is next drawn (the panel open on it), so the frame after offers for it",
            .arguments = { { "text", { { "type", "string" }, { "description", "commandLine: puts this on the command line and edits it, as if typed" } } },
                { "limit", { { "type", "integer" }, { "description", "commandLine: the most offers to list, 20 by default, up to 2000" } } } },
            .handler = [this](const nlohmann::json& args) {
                return readCommandLine(args);
            } });
    }

    /**
     * devbench's `commandLine`: the Console page's command line, its usage line and offers as the last frame had them,
     * and a text put on it and edited where the call gives one.
     */
    nlohmann::json DeveloperModule::readCommandLine(const nlohmann::json& args)
    {
        if (args.contains("text")) {
            _consoleView->editCommandLine(tool::textArg(args, "text", ""));
        }
        const auto limit = args.contains("limit") ? tool::limitArg(args, 2000) : std::size_t{ 20 };
        auto offers = nlohmann::json::array();
        const auto& all = _consoleView->offers();
        for (std::size_t i = 0; i < all.size() && i < limit; ++i) {
            const auto& offer = all[i];
            if (offer.kind == console::OfferKind::Form) {
                offers.push_back({ { "kind", "form" }, { "text", offer.text }, { "name", offer.name }, { "editorId", offer.editorId }, { "plugin", offer.plugin } });
            } else {
                offers.push_back({ { "kind", offer.kind == console::OfferKind::Recent ? "recent" : "command" }, { "text", offer.text } });
            }
        }
#ifdef ENABLE_FALLOUT_VR
        const bool keyboardOpen = f4cf::imgui::keyboard().isOpen();
#else
        const bool keyboardOpen = false;
#endif
        auto found = nlohmann::json::array();
        for (std::size_t i = 0; i < _consoleView->found().size() && i < limit; ++i) {
            found.push_back(_consoleView->found()[i].command->name);
        }
        return { { "text", _consoleView->commandLine() },
            { "found", std::move(found) },
            { "foundTotal", _consoleView->found().size() },
            { "foundPointed", _consoleView->foundPointed() ? nlohmann::json(_consoleView->found()[*_consoleView->foundPointed()].command->name) : nlohmann::json(nullptr) },
            { "edited", _consoleView->commandLineEdited() },
            { "keyboardOpen", keyboardOpen },
            { "usage", _consoleView->usageShown() },
            { "keeps", _consoleView->keepTarget() },
            { "pointed", _consoleView->offerPointed() ? nlohmann::json(all[*_consoleView->offerPointed()].text) : nlohmann::json(nullptr) },
            { "total", all.size() },
            { "offers", std::move(offers) } };
    }

    /**
     * Opens a leveled list's page under the page shown, a page of its own for each, as its Open does; false for a form
     * that is no list of items or NPCs, or with no page shown.
     */
    bool DeveloperModule::openList(const std::uint32_t formId)
    {
        const auto facts = lists::readFacts(formId);
        if (!facts) {
            return false;
        }
        auto page = std::make_shared<lists::ListPageView>(lists::ListPageHost{ .facts = lists::readFacts,
                                                              .open =
                                                                  [this](const std::uint32_t inner) {
                                                                      openList(inner);
                                                                  },
                                                              .run =
                                                                  [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                                                                      _context.panel.runRow(actionId, params, std::move(onResult));
                                                                  } },
            formId);
        return _context.panel.openChild(std::move(page), facts->editorId);
    }

    /**
     * The leveled lists, the globals, the settings and the sounds may be read from now on.
     */
    void DeveloperModule::onGameDataLoaded()
    {
        lists::setGameDataLoaded();
        settings::setGameDataLoaded();
        sounds::setGameDataLoaded();
    }

    /**
     * Reads the game's commands and starts reading the leveled lists, the globals, the settings and the sounds on workers, so the
     * search finds them.
     */
    void DeveloperModule::onSearchStarted()
    {
        console::gameCommands();
        lists::leveledIndex(common::Await::No);
        settings::globalIndex(common::Await::No);
        settings::settingIndex(common::Await::No);
        sounds::soundIndex(common::Await::No);
        player::perkChart(common::Await::No);
    }

    /**
     * On a new game and each save load: what the debug views kept of the session before dropped, and the globals' values
     * from before their changes; the sound that plays stopped. What changed keeps its mark.
     */
    void DeveloperModule::onSessionLoaded()
    {
        debugviews::onDebugViewsSessionLoaded();
        debugviews::onReferenceViewsSessionLoaded();
        debugviews::onHitReadoutSessionLoaded();
        events::onEventsSessionLoaded();
        changes::onChangesSessionLoaded();
        sounds::onSoundsSessionLoaded();
        settings::onValuesSessionLoaded();
    }

    /**
     * Each frame while the mod is in use: the debug views.
     */
    void DeveloperModule::onFrameUpdate()
    {
        debugviews::onReferenceViewsFrameUpdate();
        debugviews::onHitReadoutFrameUpdate();
    }

    /**
     * Each frame, the mod in use or not: devbench's hit watch, which a query starts without the panel.
     */
    void DeveloperModule::onEveryFrameUpdate()
    {
        debugviews::onDebugViewsFrameUpdate();
    }

    /**
     * Developer: Console, Checkpoints, Leveled lists, Globals, Game settings and Conditions, their views; Debug views, which references
     * then what to draw of them, what the player never sees and the target; Damage, the readout's switch and Last hits,
     * Events, the watch's switch, what to watch and the events, What changed and Sounds, their views.
     */
    ui::Area DeveloperModule::panelArea() const
    {
        return { .id = "developer",
            .pages = { { .id = "console", .view = _consoleView },
                { .id = "checkpoints", .view = _checkpointsView },
                { .id = "lists", .view = _listsView },
                { .id = "globals", .view = _globalsView },
                { .id = "settings", .view = _settingsView },
                { .id = "conditions", .view = _conditionsView },
                { .id = "debugViews",
                    .rows = { { .actionId = debugviews::KINDS, .section = "which" },
                        { .actionId = debugviews::WITHIN, .section = "which" },
                        { .actionId = debugviews::BOUNDS, .section = "draw" },
                        { .actionId = debugviews::AXES, .section = "draw" },
                        { .actionId = debugviews::NAMES, .section = "draw" },
                        { .actionId = debugviews::MARKERS, .section = "unseen" },
                        { .actionId = debugviews::VOLUMES, .section = "unseen" },
                        { .actionId = debugviews::PRECOMBINED, .section = "unseen" },
                        { .actionId = debugviews::MISSING_MODELS, .section = "unseen", .below = debugviews::drawKindsLegend },
                        { .actionId = debugviews::COLLISION_STATIC, .section = "collision" },
                        { .actionId = debugviews::COLLISION_PHYSICS, .section = "collision" },
                        { .actionId = debugviews::COLLISION_ANIMATED, .section = "collision" },
                        { .actionId = debugviews::COLLISION_ZONES, .section = "collision", .below = debugviews::drawLayersLegend },
                        { .actionId = debugviews::SKELETON, .section = "target" },
                        { .actionId = debugviews::BONE_NAMES, .section = "target" } } },
                { .id = "damage", .view = _damageView, .viewActions = { debugviews::DAMAGE, debugviews::DAMAGE_TAKEN } },
                { .id = "events", .view = _eventsView, .viewActions = { events::WATCH } },
                { .id = "changes", .view = _changesView },
                { .id = "sounds", .view = _soundsView, .viewActions = { sounds::PLAY_SOUND } } } };
    }
}
