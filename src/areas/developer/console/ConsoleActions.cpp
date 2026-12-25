#include "ConsoleActions.h"

#include <string>

#include "ConsoleCommands.h"
#include "ConsoleShortcuts.h"
#include "core/common/Texts.h"
#include "core/game/Console.h"
#include "files/ModFiles.h"
#include "files/ShippedList.h"

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::areas::developer::console;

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
     * frame, so what it prints comes then, in the console's lines after `fromLine`. It runs in a Survival save too:
     * the game's bEnableConsoleMenuDuringSurvival only keeps the console menu from opening on its key.
     */
    ActionResult runCommand(const Params& params)
    {
        const auto lines = commandLines(params.getString("command"));
        if (lines.empty()) {
            return ActionResult::refused(common::text("developer.console.empty"));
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

    /**
     * Keeps a command as a shortcut at the end of the shortcut file, named by its text, the file's comments and order
     * kept: the file read again first, so a hand edit is not written over, and written with its shipped defaults first
     * where it is missing. A shortcut that runs the command already is told and nothing is added. One command alone: a
     * line of several is refused.
     */
    ActionResult keepCommand(const std::filesystem::path& file, const Params& params)
    {
        const auto lines = commandLines(params.getString("command"));
        if (lines.size() != 1) {
            return ActionResult::refused(common::text(lines.empty() ? "developer.console.keep.nothing" : "developer.console.keep.oneLine"));
        }
        const auto& command = lines.front();
        const auto read = cheats_tools::files::readShippedList(SHORTCUTS_LIST, file);
        if (!read.error.empty()) {
            return ActionResult::refused(common::formatText("developer.console.keep.notRead", read.error));
        }
        const auto keep = keepShortcut(read.text, command);
        if (!keep.error.empty()) {
            return ActionResult::refused(common::formatText("developer.console.keep.notRead", keep.error));
        }
        if (keep.already) {
            auto result = ActionResult::done(common::formatText("developer.console.keep.already", command, *keep.already));
            result.data = { { "name", *keep.already }, { "added", false } };
            return result;
        }
        if (const auto error = cheats_tools::files::writeModFile(file, keep.text); !error.empty()) {
            return ActionResult::failed(common::formatText("developer.console.keep.notWritten", error));
        }
        logger::info("Console: kept '{}' as a shortcut", command);
        auto result = ActionResult::done(common::formatText("developer.console.keep.done", command));
        result.data = { { "name", command }, { "added", true } };
        return result;
    }
}

namespace cheats_tools::areas::developer::console
{
    /**
     * Registers the console's actions: a command given to the game as typed into the console, persistent, as what a
     * command changes is the game's, and the game queues it, so a press may run it while the panel's frame is built; and
     * Keep, which keeps a command as a shortcut in `shortcutsFile`, persistent too, and neither a favorite nor a recent run.
     */
    void registerConsoleActions(ActionRegistry& registry, const std::filesystem::path& shortcutsFile)
    {
        registry.add({ .id = RUN_COMMAND,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "command", .type = ParamType::String } },
            .run = runCommand,
            .describe = describeCommand });
        registry.add({ .id = KEEP_SHORTCUT,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "command", .type = ParamType::String } },
            .run =
                [shortcutsFile](const Params& params) {
                    return keepCommand(shortcutsFile, params);
                },
            .favorite = false,
            .recent = false,
            .describe = describeCommand });
    }
}
