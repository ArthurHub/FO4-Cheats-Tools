#pragma once

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"

namespace cheats_tools::areas::player
{
    inline constexpr auto INFINITE_FUSION_CORE = "player.infiniteFusionCore";
    inline constexpr auto POWER_ARMOR_NEVER_BREAKS = "player.powerArmorNeverBreaks";

    void registerPowerArmorCheats(actions::ActionRegistry& registry);
    void onPowerArmorFrameUpdate();
    void onPowerArmorSessionLoaded();
    void onPowerArmorGameSaving();
    void onPowerArmorGameSaved();
    void addPowerArmorCheats(nlohmann::json& cheats);
    nlohmann::json readPowerArmor();
}
