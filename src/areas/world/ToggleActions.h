#pragma once

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"

namespace cheats_tools::areas::world
{
    // what the console's world switches stop, temporary, each with `on` while it is stopped
    inline constexpr auto NO_AI = "world.noAI";
    inline constexpr auto NO_COMBAT_AI = "world.noCombatAI";
    inline constexpr auto NO_DETECTION = "world.noDetection";
    inline constexpr auto NO_MOVEMENT = "world.noMovement";
    inline constexpr auto NO_ANIMATIONS = "world.noAnimations";
    inline constexpr auto NO_SCHEDULES = "world.noSchedules";
    inline constexpr auto NO_GRASS = "world.noGrass";

    void registerToggleActions(actions::ActionRegistry& registry);
    void onTogglesSessionLoaded();
    nlohmann::json readToggles();
}
