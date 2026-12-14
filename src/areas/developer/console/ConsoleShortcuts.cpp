#include "ConsoleShortcuts.h"

#include <format>

#include <toml++/toml.hpp>

#include "favorites/Favorites.h"
#include "files/ShippedList.h"
#include "files/Toml.h"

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

    /**
     * Appends a command to a shortcut file's text as a `[[shortcut]]` of its own, named by the command and running it,
     * after the file's last line, so its comments, order and line ends stay as they are. Nothing is appended where a
     * shortcut runs exactly that command already, alone; a file that is not TOML gives its error, as does one the entry
     * would not leave TOML (a file ending inside a multi-line value).
     */
    ShortcutKeep keepShortcut(const std::string_view fileText, const std::string_view command)
    {
        ShortcutKeep keep;
        const auto read = parseShortcuts(fileText);
        if (!read.error.empty()) {
            keep.error = read.error;
            return keep;
        }
        for (const auto& shortcut : read.shortcuts) {
            if (shortcut.commands.size() == 1 && shortcut.commands.front() == command) {
                keep.already = shortcut.name;
                return keep;
            }
        }
        const std::string_view lineEnd = fileText.contains("\r\n") ? "\r\n" : "\n";
        const auto last = fileText.find_last_not_of(" \t\r\n");
        keep.text = last == std::string_view::npos ? std::string() : std::string(fileText.substr(0, last + 1)) + std::string(lineEnd) + std::string(lineEnd);
        const auto quoted = favorites::tomlString(command);
        keep.text += "[[shortcut]]" + std::string(lineEnd) + "name = " + quoted + std::string(lineEnd) + "commands = [" + quoted + "]" + std::string(lineEnd);
        if (const auto check = files::parseToml(keep.text); std::holds_alternative<std::string>(check)) {
            keep = { .error = std::get<std::string>(check) };
        }
        return keep;
    }
}
