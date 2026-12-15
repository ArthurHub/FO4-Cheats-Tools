#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "Resources.h"
#include "files/ShippedListDef.h"

namespace cheats_tools::areas::items
{
    // the kits file, in the mod's folder
    inline constexpr auto KITS_FILE = "ItemKits.toml";
    inline constexpr files::ShippedListDef KITS_LIST{ .file = KITS_FILE, .resource = IDR_KITS, .key = "kit" };

    // the most copies of an item with mods or a name a kit adds, each one its own stack and writes
    inline constexpr int MAX_KIT_COPIES = 100;

    /**
     * An object mod a kit's item is given: its plugin's file name and its form ID within that plugin.
     */
    struct KitItemMod
    {
        std::string plugin;
        std::uint32_t localId = 0;
    };

    /**
     * An item of a kit: its plugin's file name, its form ID within that plugin, how many, the mods each copy is given
     * in order, none for the item as the game builds it, and the custom name each copy is given, empty for the game's.
     */
    struct KitItem
    {
        std::string plugin;
        std::uint32_t localId = 0;
        int count = 1;
        std::vector<KitItemMod> mods;
        std::string name;

        /**
         * Whether the item is added a copy at a time, as each copy is written after it is added.
         */
        [[nodiscard]] bool byCopy() const
        {
            return !mods.empty() || !name.empty();
        }
    };

    /**
     * An item kit: a named set of items that Items » Kits adds in one go, and the section it is listed in, empty for
     * the page's own (Kits).
     */
    struct ItemKit
    {
        std::string name;
        std::string section;
        std::vector<KitItem> items;
    };

    /**
     * What a read of the kits file gave: the kits in its order, how many kits and items it left out for missing what
     * they need, and what was wrong where the file is not TOML or cannot be read, with no kits then.
     */
    struct KitsRead
    {
        std::vector<ItemKit> kits;
        int skipped = 0;
        std::string error;
    };

    KitsRead parseKits(std::string_view text);
    KitsRead readKits(const std::filesystem::path& file);
}
