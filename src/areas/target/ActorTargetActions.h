#pragma once

#include <string>

#include "actions/ActionRegistry.h"

namespace cheats_tools::areas::target
{
    // persistent, each on the picked actor: its health and limbs full; `count` of its health taken; killed; alive again
    inline constexpr auto HEAL = "target.heal";
    inline constexpr auto DAMAGE = "target.damage";
    inline constexpr auto KILL = "target.kill";
    inline constexpr auto RESURRECT = "target.resurrect";
    // persistent, `value` 0 or 1: whether the picked actor is essential, and whether it can be hit
    inline constexpr auto ESSENTIAL = "target.essential";
    inline constexpr auto INVULNERABLE = "target.invulnerable";

    void registerActorTargetActions(actions::ActionRegistry& registry);
    std::string healthNote();
}
