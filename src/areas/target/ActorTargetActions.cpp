#include "ActorTargetActions.h"

#include <chrono>
#include <cmath>

#include "TargetActions.h"
#include "core/common/Texts.h"
#include "core/game/ActorValues.h"
#include "core/game/GameUtils.h"

using cheats_tools::target::Care;
using cheats_tools::target::TargetFacts;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::target::pickedReference;
    using cheats_tools::areas::target::readTarget;

    // how long a kill or a resurrection, which the game does on a later frame, may take before it has failed
    constexpr std::chrono::milliseconds LIFE_TIMEOUT{ 3000 };

    constexpr int DEFAULT_DAMAGE = 50;
    constexpr int MAX_DAMAGE = 1000000;

    /**
     * What an action on the picked actor asks of it.
     */
    enum class Needs : std::uint8_t
    {
        // only that it is in memory, as a flag of it needs
        Actor,
        // in the world, alive or dead
        Alive,
        Dead
    };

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
        if (!actor->Get3D()) {
            return common::formatText("target.isNotLoaded", facts->name);
        }
        const bool dead = f4cf::game::isDead(*actor);
        if (needs == Needs::Alive && dead) {
            return common::formatText("target.isDead", facts->name);
        }
        if (needs == Needs::Dead && !dead) {
            return common::formatText("target.isAlive", facts->name);
        }
        return {};
    }

    const RE::ActorValueInfo& healthValue()
    {
        return *RE::ActorValue::GetSingleton()->health;
    }

    /**
     * Why the picked actor must not die, empty where it may: a quest needs it. An essential one would only go down.
     */
    std::string whyNotDie()
    {
        const auto facts = readTarget();
        if (!facts || facts->care != Care::QuestCritical) {
            return {};
        }
        const auto actor = pickedActor();
        return common::formatText(actor && actor->GetEssential(false) ? "target.kill.essential" : "target.kill.questObject", facts->name);
    }

    std::string whyNotKill()
    {
        auto why = whyNotActor(Needs::Alive);
        return why.empty() ? whyNotDie() : why;
    }

    /**
     * Why the picked actor cannot be resurrected, empty where it can: the game refuses one its plugin places dead.
     */
    std::string whyNotResurrect()
    {
        auto why = whyNotActor(Needs::Dead);
        if (why.empty() && pickedActor()->GetEditorDead()) {
            why = common::formatText("target.resurrect.placedDead", readTarget()->name);
        }
        return why;
    }

    /**
     * Pending until the picked actor is dead or alive as asked, as the game kills and resurrects on a later frame: then
     * the text of the key with its name, or the failure's once the time is out. It follows the actor, not the pick.
     */
    ActionResult whenDead(const bool dead, const std::string& name, const std::string& doneKey, const std::string& failedKey)
    {
        const auto handle = pickedActor()->GetActorHandle();
        return ActionResult::pendingUntil(
            common::formatText("target.waiting", name),
            [=]() -> std::optional<ActionResult> {
                const auto actor = handle.get();
                if (!actor || f4cf::game::isDead(*actor) != dead) {
                    return std::nullopt;
                }
                return ActionResult::done(common::formatText(doneKey, name));
            },
            LIFE_TIMEOUT,
            [=] {
                return ActionResult::failed(common::formatText(failedKey, name));
            });
    }

    ActionResult heal()
    {
        if (const auto why = whyNotActor(Needs::Alive); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto name = readTarget()->name;
        pickedActor()->RestoreFullHealthAndConditions();
        logger::info("Target: healed {}", name);
        return ActionResult::done(common::formatText("target.heal.done", name));
    }

    /**
     * Takes health from the picked actor with no attacker, so nobody is blamed; refused where that would kill one a quest
     * needs, and for one the game takes no damage of.
     */
    ActionResult damage(const Params& params)
    {
        if (const auto why = whyNotActor(Needs::Alive); !why.empty()) {
            return ActionResult::refused(why);
        }
        const int amount = params.getInt(COUNT_PARAM);
        if (amount < 1 || amount > MAX_DAMAGE) {
            return ActionResult::refused(common::formatText("target.damage.range", 1, MAX_DAMAGE));
        }
        const auto name = readTarget()->name;
        const auto actor = pickedActor();
        const float before = actor->GetActorValue(healthValue());
        if (const auto why = whyNotDie(); !why.empty() && static_cast<float>(amount) >= before) {
            return ActionResult::refused(why);
        }
        const bool killed = actor->DoDamage(static_cast<float>(amount), nullptr);
        const float after = actor->GetActorValue(healthValue());
        logger::info("Target: damaged {} by {}, its health {} from {}", name, amount, after, before);
        if (!killed && after >= before) {
            return ActionResult::refused(common::formatText("target.damage.none", name));
        }
        auto result = ActionResult::done(
            killed ? common::formatText("target.damage.killed", name, amount) : common::formatText("target.damage.done", name, amount, static_cast<int>(std::lround(after))));
        result.data = { { "health", after }, { "killed", killed } };
        return result;
    }

    /**
     * Kills the picked actor as a script's Kill does with no killer: the game queues it.
     */
    ActionResult kill()
    {
        if (const auto why = whyNotKill(); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto name = readTarget()->name;
        logger::info("Target: kill {}", name);
        pickedActor()->Kill(nullptr, 0.0f, true, false);
        return whenDead(true, name, "target.kill.done", "target.kill.failed");
    }

    /**
     * Resurrects the picked actor as a script's Resurrect does (its functor, VR 0x140BB70): its inventory made anew, its
     * 3D attached again where it has some.
     */
    ActionResult resurrect()
    {
        if (const auto why = whyNotResurrect(); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto name = readTarget()->name;
        logger::info("Target: resurrect {}", name);
        const auto actor = pickedActor();
        actor->Resurrect(true, actor->Get3D() != nullptr);
        return whenDead(false, name, "target.resurrect.done", "target.resurrect.failed");
    }

    /**
     * A flag of the picked actor, on or off, a value the game saves: how it is read and set. Its row is off, saying why,
     * while no actor is picked.
     */
    Action actorFlag(const char* id, bool (*read)(RE::Actor&), void (*set)(RE::Actor&, bool on))
    {
        return { .id = id,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = VALUE_PARAM, .type = ParamType::Int } },
            .run =
                [=](const Params& params) {
                    if (const auto why = whyNotActor(Needs::Actor); !why.empty()) {
                        return ActionResult::refused(why);
                    }
                    const bool on = params.getInt(VALUE_PARAM) != 0;
                    const auto name = readTarget()->name;
                    const auto actor = pickedActor();
                    set(*actor, on);
                    if (read(*actor) != on) {
                        return ActionResult::failed(common::formatText(std::string(id) + ".failed", name));
                    }
                    logger::info("Target: {} {} for {}", id, on ? "on" : "off", name);
                    return ActionResult::done(common::formatText(std::string(id) + (on ? ".on" : ".off"), name));
                },
            .favorite = false,
            .recent = false,
            .readValue =
                [=] {
                    auto why = whyNotActor(Needs::Actor);
                    const bool enabled = why.empty();
                    return std::optional(ValueSpec{ .value = enabled && read(*pickedActor()) ? 1.0f : 0.0f, .detail = std::move(why), .enabled = enabled, .toggle = true });
                } };
    }

    bool readEssential(RE::Actor& actor)
    {
        return actor.GetEssential(false);
    }

    /**
     * Overrides what the actor's record and the quest aliases it fills say, for this reference alone, as a script's
     * SetEssential.
     */
    void setEssential(RE::Actor& actor, const bool on)
    {
        if (const auto extra = actor.extraList.get()) {
            extra->SetEssentialOverridden(on);
            actor.CalculateEssentialProtected();
        }
    }

    bool readInvulnerable(RE::Actor& actor)
    {
        return actor.GetGhost();
    }

    void setInvulnerable(RE::Actor& actor, const bool on)
    {
        actor.SetGhost(on);
    }
}

namespace cheats_tools::areas::target
{
    /**
     * Registers the actions on the picked actor's health and mortality.
     */
    void registerActorTargetActions(ActionRegistry& registry)
    {
        registry.add({ .id = HEAL,
            .actionClass = ActionClass::Persistent,
            .run =
                [](const Params&) {
                    return heal();
                },
            .check =
                [](const Params&) {
                    return whyNotActor(Needs::Alive);
                } });
        registry.add({ .id = DAMAGE,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = COUNT_PARAM, .type = ParamType::Int, .defaultValue = Value(DEFAULT_DAMAGE) } },
            .run = damage,
            .describe =
                [](const Params& params) {
                    return common::formatText("target.damage.name", params.getInt(COUNT_PARAM));
                },
            .check =
                [](const Params&) {
                    return whyNotActor(Needs::Alive);
                } });
        registry.add({ .id = KILL,
            .actionClass = ActionClass::Persistent,
            .run =
                [](const Params&) {
                    return kill();
                },
            .pends = true,
            .check =
                [](const Params&) {
                    return whyNotKill();
                } });
        registry.add({ .id = RESURRECT,
            .actionClass = ActionClass::Persistent,
            .run =
                [](const Params&) {
                    return resurrect();
                },
            .pends = true,
            .check =
                [](const Params&) {
                    return whyNotResurrect();
                } });
        registry.add(actorFlag(ESSENTIAL, readEssential, setEssential));
        registry.add(actorFlag(INVULNERABLE, readInvulnerable, setInvulnerable));
    }

    /**
     * The picked actor's health under its rows, "Raider Waster: health 85 of 120"; empty while no actor is picked.
     */
    std::string healthNote()
    {
        const auto actor = pickedActor();
        const auto facts = actor ? readTarget() : std::nullopt;
        if (!facts) {
            return {};
        }
        if (f4cf::game::isDead(*actor)) {
            return common::formatText("target.health.dead", facts->name);
        }
        const auto whole = [](const float value) {
            return static_cast<int>(std::lround(value));
        };
        return common::formatText("target.health", facts->name, whole(actor->GetActorValue(healthValue())), whole(f4cf::game::getMaxActorValue(*actor, healthValue())));
    }
}
