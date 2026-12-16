#pragma once

#include <chrono>

#include "actions/ActionRegistry.h"
#include "core/common/BackgroundRead.h"
#include "items/PowerArmorSets.h"

namespace cheats_tools::areas::items
{
    // the id of the action that places a power armor set
    inline constexpr auto PLACE_POWER_ARMOR = "items.placePowerArmor";

    // how long a placed frame waits for the game to show it
    inline constexpr std::chrono::milliseconds PLACE_POWER_ARMOR_TIMEOUT{ 5000 };

    void registerPowerArmorActions(actions::ActionRegistry& registry);
    const cheats_tools::items::PowerArmorSets* powerArmorSets(f4cf::common::Await await);
}
