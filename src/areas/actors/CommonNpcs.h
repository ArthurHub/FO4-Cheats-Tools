#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "Resources.h"
#include "actors/NpcIndex.h"
#include "files/ShippedListDef.h"

namespace cheats_tools::areas::actors
{
    // the Common NPCs' file, in the mod's folder
    inline constexpr auto COMMON_NPCS_FILE = "CommonNpcs.toml";
    inline constexpr files::ShippedListDef COMMON_NPCS_LIST{ .file = COMMON_NPCS_FILE, .resource = IDR_COMMON_NPCS, .key = "group" };

    /**
     * What a read of the Common NPCs file gave: the groups in its order, how many groups and NPCs it left out for
     * missing what they need, and what was wrong where the file is not TOML or cannot be read, with no groups then.
     */
    struct CommonNpcsRead
    {
        std::vector<cheats_tools::actors::CommonGroupDef> groups;
        int skipped = 0;
        std::string error;
    };

    CommonNpcsRead parseCommonNpcs(std::string_view text);
    CommonNpcsRead readCommonNpcs(const std::filesystem::path& file);
}
