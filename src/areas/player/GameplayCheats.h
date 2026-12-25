#pragma once

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "core/game/SaveHolds.h"

namespace cheats_tools::areas::player
{
    inline constexpr auto INFINITE_ITEMS = "player.infiniteItems";
    inline constexpr auto ALWAYS_LEGENDARY = "player.alwaysLegendary";
    inline constexpr auto INSTANT_TERMINALS = "player.instantTerminals";
    inline constexpr auto NO_SURVIVAL_NEEDS = "player.noSurvivalNeeds";

    // Survival's manager, the quest HC_Manager of Fallout4.esm, and its script. The quest has a second one, the water
    // bottles', and which a call that names none reaches differs from game to game.
    inline constexpr std::uint32_t HC_MANAGER_QUEST = 0x0000080E;
    inline constexpr auto HC_MANAGER_SCRIPT = "Hardcore:HC_ManagerScript";

    void registerGameplayCheats(actions::ActionRegistry& registry, f4cf::game::SaveHolds& holds);
    void onGameplayFrameUpdate();
    void onGameplaySessionLoaded();
    void addGameplayCheats(nlohmann::json& cheats);
    nlohmann::json readGameplay();
}
