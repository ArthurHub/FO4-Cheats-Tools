#pragma once

#include <functional>

#include "actions/ActionRegistry.h"
#include "areas/conditions/ConditionForms.h"
#include "core/game/SaveHolds.h"

namespace cheats_tools::areas::target
{
    // persistent, each on the picked actor: it moved to the player; `value` 0 or 1: whether it is the player's teammate
    inline constexpr auto BRING = "target.bring";
    inline constexpr auto TEAMMATE = "target.teammate";
    // persistent: its combat with the player started, and ended with it attacking nobody of its own accord
    inline constexpr auto ATTACK_YOU = "target.attackYou";
    inline constexpr auto CALM = "target.calm";
    // persistent: it chooses its AI package again; read-only: opens the page of the conditions of the one it runs
    inline constexpr auto CHOOSE_PACKAGE = "target.choosePackage";
    inline constexpr auto PACKAGE_CONDITIONS = "target.packageConditions";
    // temporary, `value` 0 or 1: the picked actor's AI off, held on one actor at a time
    inline constexpr auto NO_AI = "target.noAI";
    // persistent, `value` one of the game's levels, from 0
    inline constexpr auto AGGRESSION = "target.aggression";
    inline constexpr auto CONFIDENCE = "target.confidence";
    inline constexpr auto ASSISTANCE = "target.assistance";
    // persistent, `value` a multiple of the size its plugin gives it
    inline constexpr auto SIZE = "target.size";

    // opens the page of an owner's conditions, by the name its crumb has
    using OpenConditions = std::function<void(const conditions::Owner& owner, const std::string& name)>;

    void registerActorStateActions(actions::ActionRegistry& registry, f4cf::game::SaveHolds& holds, OpenConditions openConditions);
    void onActorStateSessionLoaded();
}
