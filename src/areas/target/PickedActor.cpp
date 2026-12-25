#include "PickedActor.h"

#include "TargetActions.h"
#include "core/common/Texts.h"
#include "core/game/GameUtils.h"

namespace cheats_tools::areas::target
{
    /**
     * The picked actor, held while it is used; null while nothing is picked or the pick is no actor.
     */
    RE::NiPointer<RE::Actor> pickedActor()
    {
        const auto reference = pickedReference();
        return RE::NiPointer<RE::Actor>(reference ? reference->As<RE::Actor>() : nullptr);
    }

    /**
     * Why an action that needs an actor as told cannot act on the pick now, empty where it can.
     */
    std::string whyNotActor(const Needs needs)
    {
        const auto facts = readTarget();
        if (!facts) {
            return common::text("target.pickFirst");
        }
        const auto actor = pickedActor();
        if (!actor) {
            return common::formatText("target.notActor", facts->name);
        }
        if (needs == Needs::Actor) {
            return {};
        }
        if (facts->disabled) {
            return common::formatText("target.isDisabled", facts->name);
        }
        if (needs != Needs::Living && !actor->Get3D()) {
            return common::formatText("target.isNotLoaded", facts->name);
        }
        const bool dead = f4cf::game::isDead(*actor);
        if (needs != Needs::Dead && dead) {
            return common::formatText("target.isDead", facts->name);
        }
        if (needs == Needs::Dead && !dead) {
            return common::formatText("target.isAlive", facts->name);
        }
        return {};
    }

    /**
     * What the player sees the pick as, empty while nothing is picked.
     */
    std::string pickedName()
    {
        const auto facts = readTarget();
        return facts ? facts->name : std::string();
    }
}
