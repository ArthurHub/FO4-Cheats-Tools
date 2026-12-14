#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Resources.h"
#include "files/ShippedListDef.h"

namespace cheats_tools::areas::developer::console
{
    // the console shortcuts' file, in the mod's folder
    inline constexpr auto SHORTCUTS_FILE = "ConsoleShortcuts.toml";
    inline constexpr files::ShippedListDef SHORTCUTS_LIST{ .file = SHORTCUTS_FILE, .resource = IDR_SHORTCUTS, .key = "shortcut" };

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

    /**
     * What keeping a command as a shortcut gives: the file's text with it appended, or the name of the shortcut that runs
     * that command already and no text, or what was wrong where the file is not TOML.
     */
    struct ShortcutKeep
    {
        std::string text;
        std::optional<std::string> already;
        std::string error;
    };

    ShortcutsRead parseShortcuts(std::string_view text);
    ShortcutsRead readShortcuts(const std::filesystem::path& file);
    ShortcutKeep keepShortcut(std::string_view fileText, std::string_view command);
}
