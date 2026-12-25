#pragma once

#include <functional>
#include <optional>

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

    /**
     * What the weapon cheats changed of a weapon's data, as it was before them; none for what they left.
     */
    struct BeforeCheats
    {
        std::optional<float> speed;
        std::optional<cheats_tools::player::AimRecoil> recoil;
    };

    void registerWeaponActions(actions::ActionRegistry& registry, f4cf::game::HeldSettings& settings, f4cf::game::SaveHolds& holds);
    void addWeaponCheats(nlohmann::json& cheats);
    nlohmann::json readHeldWeapon();
    void withoutWeaponCheats(const std::function<void()>& change);
    BeforeCheats beforeWeaponCheats(const RE::TBO_InstanceData& data);
}
