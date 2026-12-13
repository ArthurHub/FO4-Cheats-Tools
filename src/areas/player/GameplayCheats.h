#pragma once

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "actions/CheatHolds.h"

namespace cheats_tools::areas::player
{
    inline constexpr auto INFINITE_ITEMS = "player.infiniteItems";
    inline constexpr auto ALWAYS_LEGENDARY = "player.alwaysLegendary";
    inline constexpr auto INSTANT_TERMINALS = "player.instantTerminals";
    inline constexpr auto NO_SURVIVAL_NEEDS = "player.noSurvivalNeeds";

    void registerGameplayCheats(actions::ActionRegistry& registry, actions::CheatHolds& holds);
    void onGameplayGameDataLoaded();
    void onGameplayFrameUpdate();
    void onGameplaySessionLoaded();
    void addGameplayCheats(nlohmann::json& cheats);
    nlohmann::json readGameplay();
}
