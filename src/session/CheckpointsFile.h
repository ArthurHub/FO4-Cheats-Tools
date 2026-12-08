#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "Checkpoints.h"

namespace cheats_tools::session
{
    // the checkpoints file's name in the mod's folder
    inline constexpr auto CHECKPOINTS_FILE = "Checkpoints.toml";

    CheckpointsRead parseCheckpoints(std::string_view text);
    std::string checkpointsText(const std::vector<Checkpoint>& checkpoints);
    CheckpointsRead readCheckpoints(const std::filesystem::path& file);
    std::string writeCheckpoints(const std::filesystem::path& file, const std::vector<Checkpoint>& checkpoints);
}
