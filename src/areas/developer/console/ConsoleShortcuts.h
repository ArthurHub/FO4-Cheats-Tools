#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace cheats_tools::areas::developer::console
{
    // the console shortcuts' file, in the mod's folder
    inline constexpr auto SHORTCUTS_FILE = "ConsoleShortcuts.toml";

    /**
     * A console shortcut: an entry of the Console page's list that runs its commands in order.
     */
    struct Shortcut
    {
        std::string name;
        std::vector<std::string> commands;
    };

    /**
     * What a read of the shortcut file gave: the shortcuts in its order, how many it left out for having no name or no
     * command, and what was wrong where the file is not TOML or cannot be read, with no shortcuts then.
     */
    struct ShortcutsRead
    {
        std::vector<Shortcut> shortcuts;
        int skipped = 0;
        std::string error;
    };

    ShortcutsRead parseShortcuts(std::string_view text);
    ShortcutsRead readShortcuts(const std::filesystem::path& file);
}
