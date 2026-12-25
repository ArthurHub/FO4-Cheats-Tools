#pragma once

#include "actions/ActionRegistry.h"

namespace cheats_tools::areas::player
{
    // what a doctor cures, persistent
    inline constexpr auto CURE = "player.cure";

    void registerCureActions(actions::ActionRegistry& registry);
}
