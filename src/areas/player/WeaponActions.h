#pragma once

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "core/game/HeldSettings.h"
#include "core/game/SaveHolds.h"
#include "player/WeaponCheats.h"

namespace cheats_tools::areas::player
{
    using cheats_tools::player::AUTOMATIC;
    using cheats_tools::player::NO_RECOIL;
    using cheats_tools::player::RAPID_FIRE;

    void registerWeaponActions(actions::ActionRegistry& registry, f4cf::game::HeldSettings& settings, f4cf::game::SaveHolds& holds);
    void addWeaponCheats(nlohmann::json& cheats);
    nlohmann::json readHeldWeapon();
}
