#pragma once

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "actions/HeldSettings.h"
#include "player/WeaponCheats.h"

namespace cheats_tools::areas::player
{
    using cheats_tools::player::AUTOMATIC;
    using cheats_tools::player::NO_RECOIL;
    using cheats_tools::player::RAPID_FIRE;

    void registerWeaponActions(actions::ActionRegistry& registry, actions::HeldSettings& settings);
    void onWeaponFrameUpdate();
    void onWeaponSessionLoaded();
    void onWeaponGameSaving();
    void onWeaponGameSaved();
    void addWeaponCheats(nlohmann::json& cheats);
    nlohmann::json readHeldWeapon();
}
