#pragma once

#include <string>

#include "actions/ActionRegistry.h"
#include "world/ClearArea.h"

namespace cheats_tools::areas::world
{
    // the prefix of the three actions on every actor near the player: "clearArea.kill", "clearArea.pacify", "clearArea.resurrect"
    inline constexpr auto CLEAR_AREA_PREFIX = "clearArea.";

    [[nodiscard]] std::string clearAreaActionId(cheats_tools::world::ClearArea what);
    void registerClearAreaActions(actions::ActionRegistry& registry);
}
