#include "ConsoleActions.h"

#include <string>

#include "Config.h"
#include "ConsoleCommands.h"
#include "areas/developer/SessionActions.h"
#include "core/common/Texts.h"
#include "core/game/Console.h"
#include "core/game/GameUtils.h"

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::areas::developer::console;

    using cheats_tools::areas::developer::isSurvival;

    // the game setting that lets the console run in a Survival save, which the mod sets while bConsoleInSurvival is on
    constexpr auto CONSOLE_IN_SURVIVAL_SETTING = "bEnableConsoleMenuDuringSurvival:General";

    /**
     * A run's commands as one line, "; " between them, as the console takes several.
     */
    std::string describeCommand(const Params& params)
    {
        std::string text;
        for (const auto& line : commandLines(params.getString("command"))) {
            text += text.empty() ? line : "; " + line;
        }
        return text;
    }

    /**
     * Gives a command to the game, one or more lines in order, as typed into the console. The game runs each on a later
     * frame, so what it prints comes then, in the console's lines after `fromLine`. In a Survival save it is refused
     * unless bConsoleInSurvival is on, which also allows the console there, as Cheat Terminal does.
     */
    ActionResult runCommand(const Params& params)
    {
        const auto lines = commandLines(params.getString("command"));
        if (lines.empty()) {
            return ActionResult::refused(common::text("developer.console.empty"));
        }
        if (isSurvival()) {
            if (!cheats_tools::g_config.consoleInSurvival) {
                return ActionResult::refused(common::text("developer.console.survival"));
            }
            if (const auto setting = f4cf::game::getIniSetting(CONSOLE_IN_SURVIVAL_SETTING); setting && !setting->GetBinary()) {
                logger::info("Survival save: {} set on for the session", CONSOLE_IN_SURVIVAL_SETTING);
                setting->SetBinary(true);
            }
        }

        std::uint64_t fromLine = 0;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            logger::info("Console: run '{}'", lines[i]);
            const auto before = f4cf::game::console::executeCommand(lines[i]);
            if (i == 0) {
                fromLine = before;
            }
        }

        auto result =
            ActionResult::done(lines.size() == 1 ? common::formatText("developer.console.ranOne", lines.front()) : common::formatText("developer.console.ran", lines.size()));
        result.data = { { "fromLine", static_cast<int>(fromLine) }, { "commands", static_cast<int>(lines.size()) }, { "capturing", f4cf::game::console::isCapturing() } };
        return result;
    }
}

namespace cheats_tools::areas::developer::console
{
    /**
     * Registers the console's action: a command given to the game as typed into the console, persistent, as what a
     * command changes is the game's. The game queues it, so a press may run it while the panel's frame is built.
     */
    void registerConsoleActions(ActionRegistry& registry)
    {
        registry.add({ .id = RUN_COMMAND,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "command", .type = ParamType::String } },
            .run = runCommand,
            .describe = describeCommand });
    }
}
