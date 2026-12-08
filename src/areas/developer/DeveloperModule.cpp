#include "DeveloperModule.h"

#include "Config.h"
#include "SessionActions.h"
#include "console/ConsoleActions.h"
#include "console/GameConsole.h"
#include "core/game/Console.h"
#include "session/CheckpointsFile.h"

namespace cheats_tools::areas::developer
{
    /**
     * Registers the area's actions, and makes the Console page's view over the game's console, its history and shortcuts
     * in files of the mod's folder.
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
    }

    /**
     * Developer: Console, its view.
     */
    ui::Area DeveloperModule::panelArea() const
    {
        return { .id = "developer", .pages = { { .id = "console", .view = _consoleView } } };
    }
}
