#pragma once

#include <filesystem>

#include "actions/ActionRegistry.h"
#include "actions/SessionTracker.h"

namespace cheats_tools::areas::developer
{
    // the ids of the session's actions: Where am I (devbench's), Save (`name`, empty for where the player is) and Rerun
    inline constexpr auto WHERE_AM_I = "developer.whereAmI";
    inline constexpr auto SAVE = "session.save";
    inline constexpr auto RERUN = actions::RERUN_ACTION;

    void registerSessionActions(actions::ActionRegistry& registry, const actions::SessionTracker& tracker, const std::filesystem::path& checkpointsFile);
    [[nodiscard]] bool isSurvival();
}
