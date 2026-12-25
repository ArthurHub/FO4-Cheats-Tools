#pragma once

#include <array>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "core/game/HeldSettings.h"
#include "player/HookCheats.h"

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
    inline constexpr auto NO_FAST_TRAVEL_TIME = "player.noFastTravelTime";
    // through the perk entry-point hook, the plain-std table's (player/HookCheats)
    using cheats_tools::player::ALWAYS_CRITICAL;
    using cheats_tools::player::EASY_LOCKPICKING;
    using cheats_tools::player::LONGER_CHEMS;
    using cheats_tools::player::MORE_STORED_CRITICALS;
    using cheats_tools::player::NO_SPREAD;
    using cheats_tools::player::NO_SWAY;
    using cheats_tools::player::ONE_SHOT_KILL;
    using cheats_tools::player::PERFECT_STEALTH;
    using cheats_tools::player::PERFECT_VATS;
    // the hook cheats' magnitudes, config values set from their rows under the cheat
    inline constexpr auto CHEM_DURATION = "player.chemDuration";
    inline constexpr auto STORED_CRITICALS = "player.storedCriticals";

    // the values, persistent
    inline constexpr auto HEALTH = "player.health";
    inline constexpr auto AP = "player.ap";
    inline constexpr auto RADIATION = "player.radiation";
    inline constexpr auto RESTORE = "player.restore";
    inline constexpr auto CARRY_WEIGHT_BONUS = "player.carryWeightBonus";
    inline constexpr auto SPEED = "player.speed";
    inline constexpr auto ANIMATION_SPEED = "player.animationSpeed";
    inline constexpr auto JUMP_HEIGHT = "player.jumpHeight";
    // the chances, vanilla globals the game saves, as percentages
    inline constexpr auto PACIFY_CHANCE = "player.pacifyChance";
    inline constexpr auto STRANGER_CHANCE = "player.strangerChance";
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

    // any actor value of the player, by its form (ActorValueEdits.h), and its way back
    inline constexpr auto SET_ACTOR_VALUE = "player.setActorValue";
    inline constexpr auto RESET_ACTOR_VALUE = "player.resetActorValue";

    // an effect on the player ended, a spell given or taken away, and one cast (areas/effects/EffectActions.h)
    inline constexpr auto END_EFFECT = "player.endEffect";
    inline constexpr auto SET_SPELL = "player.setSpell";
    inline constexpr auto CAST_SPELL = "player.castSpell";

    void registerPlayerActions(actions::ActionRegistry& registry, f4cf::game::HeldSettings& settings);
    void onFrameUpdate();
    void onSessionLoaded();
    nlohmann::json readPlayer(const actions::ActionRegistry& registry);
    nlohmann::json readActiveEffects(const nlohmann::json& args);
}
