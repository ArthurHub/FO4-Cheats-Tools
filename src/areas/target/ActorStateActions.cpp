#include "ActorStateActions.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "PickedActor.h"
#include "TargetActions.h"
#include "areas/actors/CompanionActions.h"
#include "core/common/Texts.h"
#include "core/game/ActorValues.h"
#include "core/game/Conditions.h"
#include "core/game/GameUtils.h"
#include "core/game/Hostility.h"
#include "core/game/PlayerNodes.h"

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::target::Needs;
    using cheats_tools::areas::target::pickedActor;
    using cheats_tools::areas::target::pickedName;
    using cheats_tools::areas::target::whyNotActor;

    // how long a combat may take to start or to end, which the game does over some frames
    constexpr std::chrono::milliseconds COMBAT_TIMEOUT{ 4000 };

    // the reference's own scale, in hundredths, as the game keeps it, and the range the game takes
    constexpr float SCALE_UNITS = 100.0f;
    constexpr float MIN_SIZE = 0.1f;
    constexpr float MAX_SIZE = 10.0f;
    // the slider's end: sizes past it are for an exact value
    constexpr float ROW_MAX_SIZE = 5.0f;

    /**
     * An action on the picked actor that needs it as told: its row is off, saying why, where it is not.
     */
    Action onActor(const char* id, const Needs needs, ActionResult (*run)(RE::Actor& actor, const std::string& name), const bool pends = false)
    {
        return { .id = id,
            .actionClass = ActionClass::Persistent,
            .run =
                [=](const Params&) {
                    if (const auto why = whyNotActor(needs); !why.empty()) {
                        return ActionResult::refused(why);
                    }
                    return run(*pickedActor(), pickedName());
                },
            .pends = pends,
            .check =
                [=](const Params&) {
                    return whyNotActor(needs);
                } };
    }

    /**
     * Has the actor attack the player: angry at them first where it is no enemy, as after an assault, since the game starts no
     * fight between two that are not enemies; Calm takes that back. Pending until it attacks, which one that flees or
     * whose package ignores combat never does.
     */
    ActionResult attackYou(RE::Actor& actor, const std::string& name)
    {
        if (!f4cf::game::isHostileToPlayer(actor)) {
            actor.SetAngryAtPlayer(true);
        }
        actor.StartCombat(RE::PlayerCharacter::GetSingleton());
        logger::info("Target: {} ({:08X}) told to attack the player", name, actor.GetFormID());
        return ActionResult::pendingUntil(
            common::formatText("target.waiting", name),
            [handle = actor.GetActorHandle(), name]() -> std::optional<ActionResult> {
                const auto attacker = handle.get();
                if (!attacker || !attacker->IsInActiveCombat()) {
                    return std::nullopt;
                }
                return ActionResult::done(common::formatText("target.attackYou.done", name));
            },
            COMBAT_TIMEOUT,
            [name] {
                return ActionResult::failed(common::formatText("target.attackYou.failed", name));
            });
    }

    ActionResult calm(RE::Actor& actor, const std::string& name)
    {
        f4cf::game::pacify(actor);
        logger::info("Target: {} ({:08X}) calmed", name, actor.GetFormID());
        return ActionResult::pendingUntil(
            common::formatText("target.waiting", name),
            [handle = actor.GetActorHandle(), name]() -> std::optional<ActionResult> {
                const auto calmed = handle.get();
                if (!calmed || !f4cf::game::isPacified(*calmed)) {
                    return std::nullopt;
                }
                return ActionResult::done(common::formatText("target.calm.done", name));
            },
            COMBAT_TIMEOUT,
            [name] {
                return ActionResult::failed(common::formatText("target.calm.failed", name));
            });
    }

    ActionResult choosePackage(RE::Actor& actor, const std::string& name)
    {
        actor.EvaluatePackage();
        const auto package = f4cf::game::getPackageScope(actor).owner;
        logger::info("Target: {} ({:08X}) chooses its package again, runs {:08X}", name, actor.GetFormID(), package ? package->GetFormID() : 0);
        return ActionResult::done(common::formatText("target.choosePackage.done", name));
    }

    /**
     * Makes the actor the player's teammate or not one, a flag the game saves: its allies and enemies are the player's from
     * then on. One hostile to the player is made their ally first, as it would go on fighting them.
     */
    ActionResult setTeammate(const Params& params)
    {
        if (const auto why = whyNotActor(Needs::Alive); !why.empty()) {
            return ActionResult::refused(why);
        }
        const bool on = params.getInt(VALUE_PARAM) != 0;
        const auto actor = pickedActor();
        const auto name = pickedName();
        if (on && f4cf::game::isHostileToPlayer(*actor)) {
            f4cf::game::makePlayerAlly(*actor);
            f4cf::game::makePeaceWithPlayer(*actor);
        }
        actor->SetPlayerTeammate(on, on, false);
        if (RE::IsPlayerTeammate(*actor) != on) {
            return ActionResult::failed(common::formatText("target.teammate.failed", name));
        }
        logger::info("Target: {} ({:08X}) is {} teammate", name, actor->GetFormID(), on ? "a" : "no");
        return ActionResult::done(common::formatText(on ? "target.teammate.on" : "target.teammate.off", name));
    }

    ValueSpec readTeammate()
    {
        auto why = whyNotActor(Needs::Alive);
        const bool enabled = why.empty();
        return { .value = enabled && RE::IsPlayerTeammate(*pickedActor()) ? 1.0f : 0.0f, .detail = std::move(why), .enabled = enabled, .toggle = true };
    }

    /**
     * One of the actor values that say how an actor behaves, chosen from the levels the game knows, by their texts
     * "<id>.0" and on. It is set through its base, so the game saves it.
     */
    Action behavior(const char* id, RE::ActorValueInfo* RE::ActorValue::* value, const int levels)
    {
        const std::string key = id;
        const auto infoOf = [value] {
            return RE::ActorValue::GetSingleton()->*value;
        };
        return { .id = id,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = VALUE_PARAM, .type = ParamType::Int } },
            .run =
                [=](const Params& params) {
                    if (const auto why = whyNotActor(Needs::Actor); !why.empty()) {
                        return ActionResult::refused(why);
                    }
                    const int level = params.getInt(VALUE_PARAM);
                    if (level < 0 || level >= levels) {
                        return ActionResult::refused(common::formatText("target.behavior.range", levels - 1));
                    }
                    const auto actor = pickedActor();
                    const auto name = pickedName();
                    f4cf::game::setActorValueThroughBase(*actor, *infoOf(), static_cast<float>(level));
                    logger::info("Target: {} of {} ({:08X}) set to {}", id, name, actor->GetFormID(), level);
                    return ActionResult::done(common::formatText(key + ".done", name, common::text(key + "." + std::to_string(level))));
                },
            .favorite = false,
            .recent = false,
            .readValue =
                [=] {
                    auto why = whyNotActor(Needs::Actor);
                    std::vector<std::string> choices;
                    for (int level = 0; level < levels; ++level) {
                        choices.push_back(common::text(key + "." + std::to_string(level)));
                    }
                    const bool enabled = why.empty();
                    const float at = enabled ? std::clamp(std::round(pickedActor()->GetActorValue(*infoOf())), 0.0f, static_cast<float>(levels - 1)) : 0.0f;
                    return std::optional(ValueSpec{ .value = at,
                        .max = static_cast<float>(levels - 1),
                        .detail = std::move(why),
                        .choices = std::move(choices),
                        .dropdown = true,
                        .enabled = enabled });
                } };
    }

    ActionResult setSize(const Params& params)
    {
        if (const auto why = whyNotActor(Needs::Actor); !why.empty()) {
            return ActionResult::refused(why);
        }
        const float size = params.getFloat(VALUE_PARAM);
        if (!(size >= MIN_SIZE && size <= MAX_SIZE)) {
            return ActionResult::refused(common::formatText("target.size.range", MIN_SIZE, MAX_SIZE));
        }
        const auto actor = pickedActor();
        const auto name = pickedName();
        actor->SetScale(size);
        const float now = static_cast<float>(actor->refScale) / SCALE_UNITS;
        logger::info("Target: the size of {} ({:08X}) set to {}, is {}", name, actor->GetFormID(), size, now);
        return ActionResult::done(common::formatText("target.size.done", name, now));
    }

    ValueSpec readSize()
    {
        auto why = whyNotActor(Needs::Actor);
        const bool enabled = why.empty();
        return { .value = enabled ? static_cast<float>(pickedActor()->refScale) / SCALE_UNITS : 1.0f,
            .min = MIN_SIZE,
            .max = ROW_MAX_SIZE,
            .step = 0.1f,
            .decimals = 1,
            .unit = "×",
            .detail = std::move(why),
            .enabled = enabled };
    }

    /**
     * Why the conditions of the pick's package cannot be shown, empty where they can: it runs none.
     */
    std::string whyNoPackage()
    {
        auto why = whyNotActor(Needs::Actor);
        if (why.empty() && !f4cf::game::getPackageScope(*pickedActor()).owner) {
            why = common::formatText("target.packageConditions.none", pickedName());
        }
        return why;
    }
}

namespace cheats_tools::areas::target
{
    /**
     * Registers the actions on what the picked actor does: with the player, in combat, by its AI, and its size.
     */
    void registerActorStateActions(ActionRegistry& registry, OpenConditions openConditions)
    {
        registry.add(onActor(BRING, Needs::Living, [](RE::Actor& actor, const std::string&) {
            return actors::bringActor(actor);
        }));
        registry.add({ .id = TEAMMATE,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = VALUE_PARAM, .type = ParamType::Int } },
            .run = setTeammate,
            .favorite = false,
            .recent = false,
            .readValue = [] {
                return std::optional(readTeammate());
            } });
        registry.add(onActor(ATTACK_YOU, Needs::Alive, attackYou, true));
        registry.add(onActor(CALM, Needs::Alive, calm, true));
        registry.add(onActor(CHOOSE_PACKAGE, Needs::Alive, choosePackage));
        registry.add({ .id = PACKAGE_CONDITIONS,
            .actionClass = ActionClass::ReadOnly,
            .run =
                [open = std::move(openConditions)](const Params&) {
                    if (const auto why = whyNoPackage(); !why.empty()) {
                        return ActionResult::refused(why);
                    }
                    const auto name = pickedName();
                    open({ .kind = conditions::OwnerKind::Package, .actor = pickedActor()->GetFormID() }, name);
                    return ActionResult::done(common::formatText("target.packageConditions.done", name));
                },
            .favorite = false,
            .recent = false,
            .check =
                [](const Params&) {
                    return whyNoPackage();
                } });
        registry.add(behavior(AGGRESSION, &RE::ActorValue::aggression, 4));
        registry.add(behavior(CONFIDENCE, &RE::ActorValue::confidence, 5));
        registry.add(behavior(ASSISTANCE, &RE::ActorValue::assistance, 3));
        registry.add({ .id = SIZE,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = VALUE_PARAM, .type = ParamType::Float } },
            .run = setSize,
            .favorite = false,
            .recent = false,
            .readValue = [] {
                return std::optional(readSize());
            } });
    }
}
