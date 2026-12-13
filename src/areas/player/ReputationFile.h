#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "Resources.h"
#include "files/ShippedListDef.h"

namespace cheats_tools::areas::player
{
    // the factions' file, in the mod's folder
    inline constexpr auto REPUTATION_FILE = "Reputation.toml";
    inline constexpr files::ShippedListDef REPUTATION_LIST{ .file = REPUTATION_FILE, .resource = IDR_REPUTATION, .key = "faction" };

    /**
     * A faction of the Reputation file: its name, its section (a shipped section's id, or a section of its own as
     * written), and the faction's plugin and form ID within it.
     */
    struct ReputationFaction
    {
        std::string name;
        std::string section;
        std::string plugin;
        std::uint32_t localId = 0;
    };

    /**
     * What a read of the Reputation file gave: the factions in its order, how many entries it left out for missing what
     * they need, and what was wrong where the file is not TOML or cannot be read, with no factions then.
     */
    struct ReputationRead
    {
        std::vector<ReputationFaction> factions;
        int skipped = 0;
        std::string error;
    };

    ReputationRead parseReputation(std::string_view text);
    ReputationRead readReputation(const std::filesystem::path& file);
}
