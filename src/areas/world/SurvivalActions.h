#pragma once

#include <string>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "world/SurvivalRules.h"

namespace cheats_tools::areas::world
{
    // a Survival rule's action: "survival." and the rule's id (survival.fastTravel)
    inline constexpr auto SURVIVAL_RULE_PREFIX = "survival.";
    inline constexpr auto CELL_RESPAWN_DAYS = "survival.cellRespawnDays";
    inline constexpr auto CLEARED_CELL_RESPAWN_DAYS = "survival.clearedCellRespawnDays";
    inline constexpr auto ALLOW_SURVIVAL_AGAIN = "survival.allowAgain";

    [[nodiscard]] std::string survivalRuleActionId(const cheats_tools::world::SurvivalRule& rule);
    void registerSurvivalActions(actions::ActionRegistry& registry);
    void onSurvivalFrameUpdate();
    nlohmann::json readSurvival();
}
