#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "core/game/Plugins.h"
#include "navigation/Bookmarks.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::session
{
    // the folder of the snapshots in the mod's folder
    inline constexpr auto SNAPSHOTS_FOLDER = "Snapshots";

    /**
     * A section of a snapshot: its title, its lines, and what it says where it has none.
     */
    struct SnapshotSection
    {
        std::string title;
        std::vector<std::string> lines;
        std::string none;
    };

    std::string snapshotFileName(const navigation::SavedTime& time);
    std::string snapshotText(const std::string& title, const std::vector<SnapshotSection>& sections);
    std::vector<SnapshotSection> pluginSections(const std::vector<f4cf::game::Plugin>& plugins);
    std::size_t pluginsMissingMasters(const std::vector<f4cf::game::Plugin>& plugins);
}
