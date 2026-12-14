#include "DeveloperModule.h"

#include "Config.h"
#include "SessionActions.h"
#include "console/ConsoleActions.h"
#include "console/GameCommands.h"
#include "console/GameConsole.h"
#include "core/game/Console.h"
#include "debugviews/DebugViewsActions.h"
#include "debugviews/DebugViewsQueries.h"
#include "debugviews/HitReadout.h"
#include "session/CheckpointsFile.h"
#include "tool/DevBenchTool.h"

namespace cheats_tools::areas::developer
{
    /**
     * Registers the area's actions, and makes the Console page's view over the game's console, its history and shortcuts
     * in files of the mod's folder, the Checkpoints page's over the checkpoints file and the saves folder, and the front
     * page's Saves over the same, which it gives the panel.
     */
    DeveloperModule::DeveloperModule(const ModuleContext& context)
        : AreaModule(context)
    {
        registerSessionActions(context.registry, context.tracker, modFolder() / session::CHECKPOINTS_FILE);
        console::registerConsoleActions(context.registry);
        debugviews::registerDebugViewsActions(context.registry);
        debugviews::registerHitReadout(context.registry);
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
            .shortcutsFile = modFolder() / console::SHORTCUTS_FILE });
        const CheckpointsHost checkpoints{ .read = readCheckpointsFile,
            .playerId = currentPlayerIdText,
            .saves = savedGames,
            .run = [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                _context.panel.runRow(actionId, params, std::move(onResult));
            } };
        _checkpointsView = std::make_shared<CheckpointsView>(checkpoints);
        _savesView = std::make_shared<SavesView>(checkpoints, [this] {
            _context.panel.openPageById("developer", "checkpoints");
        });
        context.panel.addFrontPageView(_savesView);
        _damageView = std::make_shared<debugviews::DamageView>(debugviews::DamageHost{ .on =
                                                                                           [&registry = context.registry] {
                                                                                               const auto action = registry.find(debugviews::DAMAGE);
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
        debugviews::addDebugViewsQuery(tool);
        console::addCommandsQuery(tool);
    }

    /**
     * On a new game and each save load: what the debug views kept of the session before dropped.
     */
    void DeveloperModule::onSessionLoaded()
    {
        debugviews::onDebugViewsSessionLoaded();
        debugviews::onReferenceViewsSessionLoaded();
        debugviews::onHitReadoutSessionLoaded();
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
     * Developer: Console and Checkpoints, their views; Debug views, which references then what to draw of them; and Damage,
     * the readout's switch and Last hits, its view.
     */
    ui::Area DeveloperModule::panelArea() const
    {
        return { .id = "developer",
            .pages = { { .id = "console", .view = _consoleView },
                { .id = "checkpoints", .view = _checkpointsView },
                { .id = "debugViews",
                    .rows = { { .actionId = debugviews::KINDS, .section = "which" },
                        { .actionId = debugviews::WITHIN, .section = "which" },
                        { .actionId = debugviews::BOUNDS, .section = "draw" },
                        { .actionId = debugviews::AXES, .section = "draw" },
                        { .actionId = debugviews::NAMES, .section = "draw", .below = debugviews::drawKindsLegend } } },
                { .id = "damage", .view = _damageView, .viewActions = { debugviews::DAMAGE } } } };
    }
}
