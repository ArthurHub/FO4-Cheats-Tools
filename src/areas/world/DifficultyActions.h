#pragma once

#include <nlohmann/json.hpp>

#include <string>

#include "actions/ActionRegistry.h"
#include "core/game/HeldSettings.h"

namespace cheats_tools::areas::world
{
    // the difficulty, Very Easy (0) to Very Hard (4), persistent, with `value`
    inline constexpr auto DIFFICULTY = "world.difficulty";
    // the damage the player takes and deals, a percentage of the game's, put back at a load, with `value`
    inline constexpr auto DAMAGE_TAKEN = "world.damageTaken";
    inline constexpr auto DAMAGE_DEALT = "world.damageDealt";

    void registerDifficultyActions(actions::ActionRegistry& registry, f4cf::game::HeldSettings& settings);
    nlohmann::json readDifficulty();
    std::string difficultyNote();
    std::string damageNote();
}
