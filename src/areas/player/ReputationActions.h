#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "ReputationFile.h"
#include "actions/ActionRegistry.h"
#include "player/Relation.h"

namespace cheats_tools::areas::player
{
    // sets how a faction treats the player: `faction` (its form), `relation` (0 Enemy to 3 Friend, the stepper's order)
    inline constexpr auto SET_RELATION = "faction.setRelation";

    void registerReputationActions(actions::ActionRegistry& registry);
    [[nodiscard]] std::string factionName(RE::TESFaction& faction);
    void onReputationGameDataLoaded();
    [[nodiscard]] bool factionLoaded(const ReputationFaction& faction);
    [[nodiscard]] std::optional<cheats_tools::player::Relation> readRelation(const ReputationFaction& faction);
    [[nodiscard]] std::optional<cheats_tools::player::Relation> defaultRelation(const ReputationFaction& faction);
    nlohmann::json readReputationQuery();
}
