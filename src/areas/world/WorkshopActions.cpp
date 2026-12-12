#include "WorkshopActions.h"

#include <algorithm>
#include <format>
#include <numbers>
#include <random>

#include <nlohmann/json.hpp>

#include "Workshops.h"
#include "actors/Spawning.h"
#include "areas/GameForms.h"
#include "areas/actors/ActorActions.h"
#include "core/common/Texts.h"
#include "core/game/GameUtils.h"

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::world::BenchKind;
    using cheats_tools::areas::world::SettlerKind;

    // the vanilla quest whose script, WorkshopParentScript, keeps every workshop and its settlers
    constexpr std::uint32_t WORKSHOP_PARENT_QUEST = 0x0002058E;
    constexpr std::uint32_t WORKSHOP_ITEM_KEYWORD = 0x00054BA6;
    constexpr int MAX_SETTLERS = 10;

    // the workshop's build size, which Halve and Double change, as Cheat Terminal does
    constexpr std::array<std::uint32_t, 2> BUILD_SIZE_VALUES{ 0x00000349, 0x0000034B };
    // its happiness and what feeds it, which Happiness to 100 sets as Cheat Terminal does: the happiness values to 100,
    // the days since the last attack to 99, the damage and missing ratings to 0
    constexpr std::array<std::uint32_t, 5> HAPPINESS_VALUES{ 0x00127238, 0x0012722C, 0x00129157, 0x00127242, 0x00127237 };
    constexpr std::uint32_t DAYS_SINCE_ATTACK = 0x00127239;
    // a workshop actor's wounded flag, WorkshopParentScript's WorkshopActorWounded: an engine actor value, no record of
    // Fallout4.esm, which HandleDeath sets and HandleRepair clears
    constexpr std::uint32_t WORKSHOP_ACTOR_WOUNDED = 0x0000033B;
    constexpr std::array<std::uint32_t, 11>
        TROUBLE_VALUES{ 0x0012722F, 0x00127231, 0x00127230, 0x00127235, 0x00127234, 0x00127233, 0x00127232, 0x0012723C, 0x0012723D, 0x0012723B, 0x001E3272 };
    constexpr float FULL_HAPPINESS = 100.0f;
    constexpr float NO_ATTACK_DAYS = 99.0f;

    // the 31 components Cheat Terminal adds, Fallout4.esm's c_<Name>_scrap
    constexpr std::array<std::uint32_t, 31> COMPONENTS_LIST{ 0x1BF72D,
        0x1BF72E,
        0x06907A,
        0x0AEC5B,
        0x1BF72F,
        0x0AEC5C,
        0x0AEC5D,
        0x0AEC5E,
        0x06907B,
        0x0AEC5F,
        0x106D99,
        0x06907C,
        0x0AEC60,
        0x06907D,
        0x1BF730,
        0x0AEC61,
        0x069087,
        0x06907E,
        0x069085,
        0x0AEC62,
        0x0AEC63,
        0x0AEC64,
        0x069086,
        0x1BF732,
        0x06907F,
        0x106D98,
        0x069081,
        0x0AEC66,
        0x069082,
        0x0731A4,
        0x0731A3 };
    constexpr int MAX_COMPONENTS = 10000;

    // every workshop unlock Cheat Terminal adds: the power armor paints, the artillery and the Railroad's clothing mods to
    // 1, and PerksQuest's stages that gate the decorations and the Hot Rod paints
    constexpr std::array<std::uint32_t, 9> UNLOCK_GLOBALS{ 0x2266F0, 0x23AD12, 0x23AD11, 0x23AD13, 0x0ADF6C, 0x22B5E7, 0x22B5E8, 0x22B5E9, 0x20DE47 };
    constexpr std::uint32_t PERKS_QUEST = 0x0004A09E;
    constexpr std::array<std::int32_t, 8> UNLOCK_STAGES{ 1400, 1410, 1420, 1430, 1440, 1500, 1510, 1520 };

    RE::PlayerCharacter* loadedPlayer()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? player : nullptr;
    }

    std::string settlerName(const SettlerKind& settler)
    {
        return common::text(std::string("workshop.settler.") + std::string(settler.id));
    }

    std::string benchName(const BenchKind& bench)
    {
        return common::text(std::string("workshop.bench.") + std::string(bench.id));
    }

    /**
     * Why an action on the settlement cannot run now: no game, or not in a settlement.
     */
    std::string whyNotInSettlement()
    {
        if (!loadedPlayer()) {
            return common::text("world.noGame");
        }
        return cheats_tools::areas::world::settlementWorkshop() ? std::string() : common::text("workshop.notInSettlement");
    }

    /**
     * Runs a settlement's action with its workshop and name, refused outside one.
     */
    template <class Run>
    ActionResult onSettlement(Run run)
    {
        if (const auto why = whyNotInSettlement(); !why.empty()) {
            return ActionResult::refused(why);
        }
        auto& workshop = *cheats_tools::areas::world::settlementWorkshop();
        return run(workshop, cheats_tools::areas::world::settlementName(workshop));
    }

    RE::ActorValueInfo* valueOf(const std::uint32_t formId)
    {
        return RE::TESForm::GetFormByID<RE::ActorValueInfo>(formId);
    }

    /**
     * The spot in front of the player for the n-th thing placed, and the angle it faces the player at.
     */
    std::pair<RE::NiPoint3, RE::NiPoint3> spotInFront(RE::PlayerCharacter& player, const cheats_tools::actors::SpawnSpot& spot)
    {
        const auto origin = player.GetPosition();
        const float heading = player.data.angle.z;
        const auto offset = cheats_tools::actors::worldOffset(spot, heading);
        return { RE::NiPoint3(origin.x + offset.x, origin.y + offset.y, origin.z), RE::NiPoint3(0.0f, 0.0f, heading + std::numbers::pi_v<float>) };
    }

    /**
     * Spawns settlers in front of the player and gives them to the settlement through the vanilla workshop script, as
     * Cheat Terminal does but by its locked call (WorkshopParentScript.AddActorToWorkshopPUBLIC, then
     * TryToAutoAssignActor where the kind works), so they count in its population and take jobs. Kept as a spawn of the
     * session, which Remove takes out of the settlement again.
     */
    ActionResult spawnSettlers(const SettlerKind& settler, const Params& params)
    {
        return onSettlement([&](RE::TESObjectREFR& workshop, const std::string& settlement) {
            const auto player = loadedPlayer();
            const auto manager = RE::TESForm::GetFormByID<RE::TESQuest>(WORKSHOP_PARENT_QUEST);
            const auto record = cheats_tools::areas::formOf({ .plugin = std::string(settler.plugin), .localId = settler.localId });
            const auto alt = settler.altLocalId ? cheats_tools::areas::formOf({ .plugin = std::string(settler.plugin), .localId = settler.altLocalId }) : nullptr;
            if (!record || !manager) {
                return ActionResult::refused(common::formatText("workshop.settler.notLoaded", settlerName(settler), settler.plugin));
            }
            const int count = std::clamp(params.getInt("count"), 1, MAX_SETTLERS);
            static std::mt19937 random{ std::random_device{}() };
            std::vector<RE::ObjectRefHandle> placed;
            for (const auto& spot : cheats_tools::actors::spawnSpots(count)) {
                const auto base = alt && (random() & 1) ? alt : record;
                auto [position, facing] = spotInFront(*player, spot);
                const auto handle = RE::ScriptUtil::PlaceAtMeFunctionBase(player, base->As<RE::TESBoundObject>(), 1, position, facing, 1.0f, false, false);
                const auto reference = handle.get();
                const auto actor = reference ? reference->As<RE::Actor>() : nullptr;
                if (!actor) {
                    continue;
                }
                f4cf::game::callPapyrusMethod(manager, "AddActorToWorkshopPUBLIC", actor, &workshop, false);
                if (settler.autoAssign) {
                    f4cf::game::callPapyrusMethod(manager, "TryToAutoAssignActor", &workshop, actor);
                }
                placed.push_back(handle);
            }
            if (placed.empty()) {
                return ActionResult::failed(common::formatText("workshop.settler.notPlaced", settlerName(settler)));
            }
            const auto spawn = cheats_tools::areas::actors::addPlaced({ .kind = cheats_tools::actors::SpawnKind::Settler,
                                                                          .record = record->GetFormID(),
                                                                          .name = settlerName(settler),
                                                                          .plugin = std::string(settler.plugin),
                                                                          .localId = settler.localId,
                                                                          .count = count },
                placed);
            logger::info("Workshop: {} x {} given to {}", placed.size(), settler.id, settlement);
            auto result = ActionResult::done(common::pluralText("workshop.settler.done", placed.size(), settlerName(settler), static_cast<int>(placed.size()), settlement));
            result.data = { { "spawned", static_cast<int>(placed.size()) }, { "spawn", spawn } };
            return result;
        });
    }

    /**
     * Places a workbench in front of the player. In a settlement it is built there, as anything built there is: the
     * vanilla workshop script's BuildObjectPUBLIC, and linked to the workshop by WorkshopItemKeyword, which the script
     * leaves to a scripted workshop object, so the settlement counts it and it can be scrapped. Outside one, a plain
     * reference the game deletes once its cell unloads, as Cheat Terminal places it; the trade caravan post only in a
     * settlement. Kept as a spawn of the session with Remove.
     */
    ActionResult placeBench(const BenchKind& bench)
    {
        const auto player = loadedPlayer();
        if (!player || !player->GetParentCell()) {
            return ActionResult::refused(common::text("world.noGame"));
        }
        const auto workshop = cheats_tools::areas::world::settlementWorkshop();
        if (bench.settlementOnly && !workshop) {
            return ActionResult::refused(common::text("workshop.notInSettlement"));
        }
        const auto furniture = RE::TESForm::GetFormByID<RE::TESBoundObject>(bench.formId);
        if (!furniture) {
            return ActionResult::failed(common::formatText("workshop.bench.notPlaced", benchName(bench)));
        }
        auto [position, facing] = spotInFront(*player, cheats_tools::actors::spawnSpots(1).front());
        const auto handle = RE::ScriptUtil::PlaceAtMeFunctionBase(player, furniture, 1, position, facing, 1.0f, workshop != nullptr, false);
        const auto reference = handle.get();
        if (!reference) {
            return ActionResult::failed(common::formatText("workshop.bench.notPlaced", benchName(bench)));
        }
        std::string settlement;
        if (workshop) {
            settlement = cheats_tools::areas::world::settlementName(*workshop);
            reference->SetLinkedRef(workshop, RE::TESForm::GetFormByID<RE::BGSKeyword>(WORKSHOP_ITEM_KEYWORD));
            if (const auto manager = RE::TESForm::GetFormByID<RE::TESQuest>(WORKSHOP_PARENT_QUEST)) {
                f4cf::game::callPapyrusMethod(manager, "BuildObjectPUBLIC", reference.get(), workshop);
            }
        } else {
            reference->SetWantsDelete(true);
        }
        const auto spawn = cheats_tools::areas::actors::addPlaced(
            { .kind = cheats_tools::actors::SpawnKind::Workbench, .record = bench.formId, .name = benchName(bench), .plugin = "Fallout4.esm", .localId = bench.formId, .count = 1 },
            { handle });
        logger::info("Workshop: {} placed{}", bench.id, workshop ? " in " + settlement : std::string(" outside a settlement"));
        auto result = ActionResult::done(
            workshop ? common::formatText("workshop.bench.done", benchName(bench), settlement) : common::formatText("workshop.bench.doneOutside", benchName(bench)));
        result.data = { { "spawn", spawn }, { "inSettlement", workshop != nullptr } };
        return result;
    }

    /**
     * Halves or doubles the settlement's build size, its base values, as Cheat Terminal does.
     */
    ActionResult scaleBuildSize(const float factor)
    {
        return onSettlement([&](RE::TESObjectREFR& workshop, const std::string& settlement) {
            for (const auto formId : BUILD_SIZE_VALUES) {
                if (const auto value = valueOf(formId)) {
                    workshop.SetBaseActorValue(*value, workshop.GetBaseActorValue(*value) * factor);
                }
            }
            logger::info("Workshop: {} build size times {}", settlement, factor);
            return ActionResult::done(common::formatText(factor > 1.0f ? "workshop.buildSize.doubled" : "workshop.buildSize.halved", settlement));
        });
    }

    ActionResult setHappiness(const Params&)
    {
        return onSettlement([](RE::TESObjectREFR& workshop, const std::string& settlement) {
            for (const auto formId : HAPPINESS_VALUES) {
                if (const auto value = valueOf(formId)) {
                    workshop.SetBaseActorValue(*value, FULL_HAPPINESS);
                }
            }
            if (const auto value = valueOf(DAYS_SINCE_ATTACK)) {
                workshop.SetBaseActorValue(*value, NO_ATTACK_DAYS);
            }
            for (const auto formId : TROUBLE_VALUES) {
                if (const auto value = valueOf(formId)) {
                    workshop.SetBaseActorValue(*value, 0.0f);
                }
            }
            logger::info("Workshop: {} happiness to 100", settlement);
            return ActionResult::done(common::formatText("workshop.happiness.done", settlement));
        });
    }

    /**
     * Repairs a workshop actor (a turret, a settler) as its workshopObjectActorScript.HandleRepair does, through the engine
     * calls behind it: a dead one resurrected as Papyrus Actor.Resurrect does (its inventory reset, its 3D attached where
     * it has it), its wounded flag cleared, then the engine's repair task.
     */
    void repairActor(RE::Actor& actor, RE::TaskQueueInterface& tasks)
    {
        if (actor.IsDead(false)) {
            actor.Resurrect(true, actor.Get3D() != nullptr);
        }
        if (const auto wounded = valueOf(WORKSHOP_ACTOR_WOUNDED)) {
            actor.SetActorValue(*wounded, 0.0f);
        }
        tasks.QueueWorkshopItemRepair(&actor);
    }

    /**
     * Repairs the settlement's damaged objects, as Cheat Terminal does: a workshop actor as its script's HandleRepair
     * does, any other through the engine's repair task, as Papyrus ObjectReference.Repair queues it.
     */
    ActionResult repair(const Params&)
    {
        return onSettlement([](RE::TESObjectREFR& workshop, const std::string& settlement) {
            const auto tasks = RE::TaskQueueInterface::GetSingleton();
            if (!tasks) {
                return ActionResult::failed(common::text("workshop.repair.failed"));
            }
            int repaired = 0;
            for (const auto& [reference, damaged] : cheats_tools::areas::world::workshopResources(workshop)) {
                if (!damaged) {
                    continue;
                }
                if (const auto actor = reference->As<RE::Actor>()) {
                    repairActor(*actor, *tasks);
                } else {
                    tasks->QueueWorkshopItemRepair(reference.get());
                }
                ++repaired;
            }
            logger::info("Workshop: {} damaged objects repaired at {}", repaired, settlement);
            return ActionResult::done(common::pluralText("workshop.repair.done", repaired, repaired, settlement));
        });
    }

    ActionResult addComponents(const Params& params)
    {
        return onSettlement([&](RE::TESObjectREFR& workshop, const std::string& settlement) {
            const int count = std::clamp(params.getInt("count"), 1, MAX_COMPONENTS);
            int added = 0;
            for (const auto formId : COMPONENTS_LIST) {
                if (const auto component = RE::TESForm::GetFormByID<RE::TESBoundObject>(formId)) {
                    workshop.AddInventoryItem(component, nullptr, count, nullptr, nullptr, nullptr);
                    ++added;
                }
            }
            logger::info("Workshop: {} x {} components added at {}", added, count, settlement);
            return ActionResult::done(common::formatText("workshop.components.done", count, added, settlement));
        });
    }

    /**
     * Adds every workshop unlock, anywhere: the vanilla globals Cheat Terminal sets and PerksQuest's stages, set as the
     * quest page sets a stage (Papyrus Quest.SetStage, which runs a stage's fragments; these stages have none).
     */
    ActionResult addUnlocks(const Params&)
    {
        if (!loadedPlayer()) {
            return ActionResult::refused(common::text("world.noGame"));
        }
        for (const auto formId : UNLOCK_GLOBALS) {
            if (const auto global = RE::TESForm::GetFormByID<RE::TESGlobal>(formId)) {
                global->value = 1.0f;
            }
        }
        if (const auto quest = RE::TESForm::GetFormByID<RE::TESQuest>(PERKS_QUEST)) {
            for (const auto stage : UNLOCK_STAGES) {
                f4cf::game::callPapyrusMethod(quest, "SetStage", stage);
            }
        }
        logger::info("Workshop: every workshop unlock added");
        return ActionResult::done(common::text("workshop.unlocks.done"));
    }

    Action settlementAction(std::string id, std::function<ActionResult(const Params&)> run, std::vector<ParamDef> params = {})
    {
        return { .id = std::move(id), .actionClass = ActionClass::Persistent, .params = std::move(params), .run = std::move(run), .check = [](const Params&) {
                    return whyNotInSettlement();
                } };
    }
}

namespace cheats_tools::areas::world
{
    std::string settlerActionId(const SettlerKind& settler)
    {
        return std::string(SETTLER_ACTION_PREFIX) + std::string(settler.id);
    }

    std::string benchActionId(const BenchKind& bench)
    {
        return std::string(BENCH_ACTION_PREFIX) + std::string(bench.id);
    }

    /**
     * Before a settler or a workbench the page placed is removed: a settler taken out of its settlement by the vanilla
     * workshop script's locked call (RemoveActorFromWorkshopPUBLIC), a workbench linked to a workshop taken out of it
     * (RemoveObjectPUBLIC), so the settlement's population and resources count them no more.
     */
    void removeFromSettlement(const bool settler, RE::TESObjectREFR& reference)
    {
        const auto manager = RE::TESForm::GetFormByID<RE::TESQuest>(WORKSHOP_PARENT_QUEST);
        if (!manager) {
            return;
        }
        if (settler) {
            if (const auto actor = reference.As<RE::Actor>()) {
                f4cf::game::callPapyrusMethod(manager, "RemoveActorFromWorkshopPUBLIC", actor);
            }
            return;
        }
        if (const auto workshop = reference.GetLinkedRef(RE::TESForm::GetFormByID<RE::BGSKeyword>(WORKSHOP_ITEM_KEYWORD))) {
            f4cf::game::callPapyrusMethod(manager, "RemoveObjectPUBLIC", &reference, workshop);
        }
    }

    /**
     * Registers World » Workshops' actions, each on the settlement the player is in when it runs, refused outside one,
     * but a workbench placed anywhere and every workshop unlock.
     */
    void registerWorkshopActions(ActionRegistry& registry)
    {
        for (const auto& settler : SETTLERS) {
            registry.add(settlementAction(settlerActionId(settler),
                [&settler](const Params& params) {
                    return spawnSettlers(settler, params);
                },
                { { .name = "count", .type = ParamType::Int, .defaultValue = 1 } }));
        }
        for (const auto& bench : BENCHES) {
            Action place{ .id = benchActionId(bench), .actionClass = ActionClass::Persistent, .run = [&bench](const Params&) {
                             return placeBench(bench);
                         } };
            if (bench.settlementOnly) {
                place.check = [](const Params&) {
                    return whyNotInSettlement();
                };
            }
            registry.add(std::move(place));
        }
        registry.add(settlementAction(HALVE_BUILD_SIZE, [](const Params&) {
            return scaleBuildSize(0.5f);
        }));
        registry.add(settlementAction(DOUBLE_BUILD_SIZE, [](const Params&) {
            return scaleBuildSize(2.0f);
        }));
        registry.add(settlementAction(HAPPINESS, setHappiness));
        registry.add(settlementAction(REPAIR, repair));
        registry.add(settlementAction(COMPONENTS, addComponents, { { .name = "count", .type = ParamType::Int, .defaultValue = 500 } }));
        registry.add({ .id = UNLOCKS, .actionClass = ActionClass::Persistent, .run = addUnlocks });
    }
}
