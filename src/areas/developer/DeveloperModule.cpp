#include "DeveloperModule.h"

#include "Config.h"
#include "SessionActions.h"
#include "console/ConsoleActions.h"
#include "console/GameConsole.h"
#include "core/game/Console.h"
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
        context.panel.setSavesView(_savesView);
    }

    /**
     * devbench's `checkpoints`: the checkpoints file as the panel's list sees it.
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
    }

    /**
     * Developer: Console and Checkpoints, their views.
     */
    ui::Area DeveloperModule::panelArea() const
    {
        return { .id = "developer", .pages = { { .id = "console", .view = _consoleView }, { .id = "checkpoints", .view = _checkpointsView } } };
    }
}
