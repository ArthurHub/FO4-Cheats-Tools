#pragma once

#include <array>

#include "actions/ActionRegistry.h"

namespace cheats_tools::areas::developer::lists
{
    // persistent: adds what a leveled item list (`list`) gives at the player's level, rolled `count` times
    inline constexpr auto ROLL_LIST = "developer.rollList";
    // persistent: places `count` of what a leveled NPC list (`list`) gives in front of the player, a spawn of the session
    inline constexpr auto SPAWN_LIST = "developer.spawnList";

    // the amounts the rows offer, the last the most a run takes
    inline constexpr std::array ROLL_STOPS{ 1, 5, 10, 25, 100 };
    inline constexpr std::array SPAWN_LIST_STOPS{ 1, 2, 5, 10, 20 };

    void registerListActions(actions::ActionRegistry& registry);
}
