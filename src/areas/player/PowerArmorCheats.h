#pragma once

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "core/game/SaveHolds.h"

namespace cheats_tools::areas::player
{
    inline constexpr auto INFINITE_FUSION_CORE = "player.infiniteFusionCore";
    inline constexpr auto POWER_ARMOR_NEVER_BREAKS = "player.powerArmorNeverBreaks";
    inline constexpr auto REPAIR_POWER_ARMOR = "player.repairPowerArmor";

    void registerPowerArmorCheats(actions::ActionRegistry& registry, f4cf::game::SaveHolds& holds);
    void onPowerArmorFrameUpdate();
    void onPowerArmorSessionLoaded();
    void addPowerArmorCheats(nlohmann::json& cheats);
    nlohmann::json readPowerArmor();
}
