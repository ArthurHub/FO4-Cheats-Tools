#pragma once

#include <chrono>
#include <string_view>

#include "actions/ActionRegistry.h"
#include "areas/LoadOrderIndex.h"
#include "items/PowerArmorSets.h"

namespace cheats_tools::areas::items
{
    // the id of the action that places a power armor set
    inline constexpr auto PLACE_POWER_ARMOR = "items.placePowerArmor";

    // the keyword of the furniture a power armor frame is
    inline constexpr std::string_view FRAME_KEYWORD = "FurnitureTypePowerArmor";

    // how long a placed frame waits for the game to show it
    inline constexpr std::chrono::milliseconds PLACE_POWER_ARMOR_TIMEOUT{ 5000 };

    bool hasKeywordId(const RE::BGSKeywordForm& keywords, std::string_view editorId);
    void registerPowerArmorActions(actions::ActionRegistry& registry);
    const cheats_tools::items::PowerArmorSets* powerArmorSets(Await await);
}
