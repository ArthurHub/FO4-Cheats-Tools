#pragma once

#include <filesystem>

#include "actions/ActionRegistry.h"
#include "actions/SessionTracker.h"

namespace cheats_tools::areas::developer
{
    // read-only: a text file of the state that matters for a bug report, in the mod's folder
    inline constexpr auto SNAPSHOT = "developer.snapshot";

    void registerSnapshotAction(actions::ActionRegistry& registry, actions::SessionTracker& tracker, const std::filesystem::path& folder);
}
