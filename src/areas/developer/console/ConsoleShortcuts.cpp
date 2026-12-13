#include "ConsoleShortcuts.h"

#include <format>

#include <toml++/toml.hpp>

#include "files/ShippedList.h"

namespace cheats_tools::areas::developer::console
{
    /**
     * The shortcuts of a file's text: each `[[shortcut]]` with a `name` and its `commands`, an array of texts or a
     * single text, in the file's order. One without a name or a command is left out and counted.
     */
    ShortcutsRead parseShortcuts(const std::string_view text)
    {
        ShortcutsRead read;
        read.error = files::forEachEntry(text, SHORTCUTS_LIST.key, read.skipped, [&read](const toml::table& shortcut) {
            Shortcut parsed{ .name = shortcut["name"].value_or(std::string()) };
            if (const auto* commands = shortcut["commands"].as_array()) {
                for (const auto& command : *commands) {
                    if (const auto value = command.value<std::string>(); value && !value->empty()) {
                        parsed.commands.push_back(*value);
                    }
                }
            } else if (const auto command = shortcut["commands"].value<std::string>(); command && !command->empty()) {
                parsed.commands.push_back(*command);
            }
            if (parsed.name.empty() || parsed.commands.empty()) {
                return false;
            }
            read.shortcuts.push_back(std::move(parsed));
            return true;
        });
        return read;
    }

    /**
     * Reads the shortcut file, writing the embedded defaults to it first where it is missing, as on the first run.
     */
    ShortcutsRead readShortcuts(const std::filesystem::path& file)
    {
        const auto read = files::readShippedList(SHORTCUTS_LIST, file);
        return read.error.empty() ? parseShortcuts(read.text) : ShortcutsRead{ .error = read.error };
    }
}
