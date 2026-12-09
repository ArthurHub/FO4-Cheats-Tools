#pragma once

#include <array>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "actions/HeldSettings.h"

namespace cheats_tools::areas::player
{
    // the cheats, temporary, each with `on`
    inline constexpr auto GOD_MODE = "player.godMode";
    inline constexpr auto IMMORTAL = "player.immortal";
    inline constexpr auto NO_CLIP = "player.noClip";
    inline constexpr auto NO_RADIATION = "player.noRadiation";
    inline constexpr auto INFINITE_AMMO = "player.infiniteAmmo";
    inline constexpr auto NO_RELOAD = "player.noReload";
    inline constexpr auto INFINITE_AP = "player.infiniteAP";
    inline constexpr auto INFINITE_CARRY_WEIGHT = "player.infiniteCarryWeight";
    inline constexpr auto NO_FALL_DAMAGE = "player.noFallDamage";
    // through the perk entry-point hook
    inline constexpr auto NO_SPREAD = "player.noSpread";
    inline constexpr auto PERFECT_STEALTH = "player.perfectStealth";

    // the values, persistent
    inline constexpr auto HEALTH = "player.health";
    inline constexpr auto AP = "player.ap";
    inline constexpr auto RADIATION = "player.radiation";
    inline constexpr auto RESTORE = "player.restore";
    inline constexpr auto CARRY_WEIGHT_BONUS = "player.carryWeightBonus";
    inline constexpr auto SPEED = "player.speed";
    inline constexpr auto ANIMATION_SPEED = "player.animationSpeed";
    inline constexpr auto JUMP_HEIGHT = "player.jumpHeight";
    // a SPECIAL stat each, in the game's order
    inline constexpr std::array<const char*, 7> SPECIAL_IDS{ "player.special.strength",
        "player.special.perception",
        "player.special.endurance",
        "player.special.charisma",
        "player.special.intelligence",
        "player.special.agility",
        "player.special.luck" };
    inline constexpr auto LEVEL = "player.level";
    inline constexpr auto ADD_XP = "player.addXP";
    inline constexpr auto ADD_PERK_POINTS = "player.addPerkPoints";

    void registerPlayerActions(actions::ActionRegistry& registry, actions::HeldSettings& settings);
    void onFrameUpdate();
    void onSessionLoaded();
    nlohmann::json readPlayer();
}
