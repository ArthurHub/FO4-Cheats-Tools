#pragma once

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"

namespace cheats_tools::areas::world
{
    // the date and time, persistent values, each with `value`
    inline constexpr auto HOUR = "world.hour";
    inline constexpr auto DAY = "world.day";
    inline constexpr auto MONTH = "world.month";
    inline constexpr auto YEAR = "world.year";
    inline constexpr auto TIMESCALE = "world.timescale";

    // the time of day held where it is, temporary, with `on`
    inline constexpr auto FREEZE_TIME = "world.freezeTime";
    // the game's speed, the global time multiplier, a temporary value with `value` (0 to 2, 1 the game's own), on while
    // not 1
    inline constexpr auto GAME_SPEED = "world.gameSpeed";

    void registerWorldActions(actions::ActionRegistry& registry);
    void onFrameUpdate();
    void onSessionLoaded();
    nlohmann::json readWorld();
}
