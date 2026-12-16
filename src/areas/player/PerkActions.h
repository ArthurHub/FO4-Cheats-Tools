#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "areas/LoadOrderIndex.h"
#include "player/PerkChart.h"

namespace cheats_tools::areas::player
{
    // a perk's rank, persistent: `perk` (its first rank's form) and `rank`
    inline constexpr auto PERK_RANK = "player.perkRank";

    void registerPerkActions(actions::ActionRegistry& registry);
    void setGameDataLoaded();
    const cheats_tools::player::PerkChart* perkChart(Await await);
    std::optional<int> perkRank(const cheats_tools::player::Perk& perk);
    std::string perkRankText(std::uint32_t formId);
    nlohmann::json readPerks(const nlohmann::json& args);
}
