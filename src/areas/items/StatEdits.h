#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "core/game/SaveHolds.h"
#include "items/ItemEdits.h"

namespace cheats_tools::areas::items
{
    // the ids of the stats' actions
    inline constexpr auto SET_STAT = "items.setStat";
    inline constexpr auto RESET_STAT = "items.resetStat";

    void registerStatActions(actions::ActionRegistry& registry, f4cf::game::SaveHolds& holds);
    std::optional<cheats_tools::items::ItemSheet> itemSheet(std::uint32_t formId, int stack);
    std::vector<std::string> statEditLines();
    nlohmann::json statsQuery(const nlohmann::json& args);
}
