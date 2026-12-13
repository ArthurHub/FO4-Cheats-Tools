#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "Resources.h"
#include "files/ShippedListDef.h"

namespace cheats_tools::areas::actors
{
    // the companions' file, in the mod's folder
    inline constexpr auto COMPANIONS_FILE = "Companions.toml";
    inline constexpr files::ShippedListDef COMPANIONS_LIST{ .file = COMPANIONS_FILE, .resource = IDR_COMPANIONS, .key = "companion" };

    /**
     * A companion of the Companions file: its name, and its reference's plugin and form ID within it.
     */
    struct CompanionEntry
    {
        std::string name;
        std::string plugin;
        std::uint32_t localId = 0;
    };

    /**
     * What a read of the Companions file gave: the companions in its order, how many entries it left out for missing
     * what they need, and what was wrong where the file is not TOML or cannot be read, with no companions then.
     */
    struct CompanionsRead
    {
        std::vector<CompanionEntry> companions;
        int skipped = 0;
        std::string error;
    };

    CompanionsRead parseCompanions(std::string_view text);
    CompanionsRead readCompanions(const std::filesystem::path& file);
}
