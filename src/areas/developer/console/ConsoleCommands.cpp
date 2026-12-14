#include "ConsoleCommands.h"

#include <algorithm>
#include <array>
#include <cctype>

namespace cheats_tools::areas::developer::console
{
    namespace
    {
        // what the game's error lines hold, in lower case: Fusion Tools' four, and those Fallout 4 VR prints for a command
        // that does not compile (seen in the game) or calls a function a script lacks
        constexpr std::array<std::string_view, 8>
            ERROR_PHRASES{ "error", "unknown command", "not found", "invalid", "missing parameter", "required for parameter", "compiled script not saved", "does not contain" };

        std::string_view trim(std::string_view text)
        {
            const auto first = text.find_first_not_of(" \t\r");
            if (first == std::string_view::npos) {
                return {};
            }
            return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
        }
    }

    /**
     * The commands of a command, one a line, trimmed, the blank lines left out: a shortcut's commands run in order.
     */
    std::vector<std::string> commandLines(std::string_view command)
    {
        std::vector<std::string> lines;
        while (!command.empty()) {
            const auto end = command.find('\n');
            if (const auto line = trim(command.substr(0, end)); !line.empty()) {
                lines.emplace_back(line);
            }
            if (end == std::string_view::npos) {
                break;
            }
            command.remove_prefix(end + 1);
        }
        return lines;
    }

    /**
     * Whether a line the console printed is an error, drawn in the error color: it holds one of the game's error phrases,
     * case ignored, as `Item 'healht' not found for parameter Actor Value.` and `Compiled script not saved!` after a
     * command that does not compile.
     */
    bool isErrorLine(const std::string_view line)
    {
        std::string folded(line);
        for (auto& ch : folded) {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        return std::ranges::any_of(ERROR_PHRASES, [&folded](const std::string_view phrase) {
            return folded.contains(phrase);
        });
    }
}
