#pragma once

#include <string>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "debugviews/HitLog.h"

namespace cheats_tools::areas::developer::debugviews
{
    inline constexpr auto DAMAGE = "debug.damage";
    inline constexpr auto DAMAGE_TAKEN = "debug.damageTaken";

    void registerHitReadout(actions::ActionRegistry& registry);
    void onHitReadoutFrameUpdate();
    void onHitReadoutSessionLoaded();
    nlohmann::json readHitReadout();
    std::deque<cheats_tools::debugviews::Hit> lastHits();
    std::string hitWho(const cheats_tools::debugviews::Hit& hit);
    std::string hitDamage(const cheats_tools::debugviews::Hit& hit);
    std::string hitDetail(const cheats_tools::debugviews::Hit& hit);
}
