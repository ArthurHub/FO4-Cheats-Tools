#pragma once

#include <nlohmann/json.hpp>

#include "FactionsView.h"
#include "actions/ActionRegistry.h"
#include "core/common/BackgroundRead.h"
#include "settings/ValueIndex.h"

// The load order's factions: the picked actor's place in them, and how each treats the player. Game thread only.
namespace cheats_tools::areas::target
{
    // persistent: `value` 0 or 1, whether the picked actor is in a faction (`faction`, its form)
    inline constexpr auto SET_MEMBER = "target.setFaction";

    void setFactionDataLoaded();
    const cheats_tools::settings::ValueIndex* factionIndex(f4cf::common::Await await);
    void registerFactionActions(actions::ActionRegistry& registry);
    void onFactionsSessionLoaded();
    FactionsHost factionsHost(ui::RowRunner run);
    nlohmann::json readFactions(const nlohmann::json& args);
}
