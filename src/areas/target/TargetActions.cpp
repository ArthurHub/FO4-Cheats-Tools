#include "TargetActions.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>

#include "Inspector.h"
#include "areas/ReferenceBox.h"
#include "areas/pointing/Aiming.h"
#include "areas/scripts/ScriptsJson.h"
#include "core/common/Texts.h"
#include "core/game/ActorValues.h"
#include "core/game/Console.h"
#include "core/game/Forms.h"
#include "core/game/GameText.h"
#include "core/game/GameUtils.h"
#include "core/game/Places.h"
#include "core/game/PlayerNodes.h"
#include "debugviews/ReferenceSelection.h"
#include "items/ItemIndex.h"
#include "search/Search.h"
#include "tool/QueryArgs.h"
#include "ui/Theme.h"
#ifdef ENABLE_FALLOUT_VR
#include "vr/debug/DebugDraw.h"
#endif

using json = nlohmann::json;
using cheats_tools::debugviews::UNITS_PER_METER;
using cheats_tools::debugviews::WITHIN_STOPS;
using cheats_tools::target::Care;
using cheats_tools::target::CareFacts;
using cheats_tools::target::NearbyRecord;
using cheats_tools::target::TargetFacts;
using f4cf::game::getLoadedPlayer;

namespace
{
    using namespace cheats_tools::actions;

    // the most references devbench's target lists
    constexpr std::size_t MAX_LIMIT = 1000;

    /**
     * What is picked: its handle, and its form ID, as a runtime form ID is given again once its reference is gone.
     */
    struct Pick
    {
        RE::ObjectRefHandle handle;
        std::uint32_t formId = 0;
    };

    std::optional<Pick> g_pick;
    // the session's spawns, the session tracker's, set at load
    const cheats_tools::actors::SpawnRegistry* g_spawns = nullptr;
    // how long the last scan of what is near took, for devbench
    double g_scanMs = 0.0;

    /**
     * A base record's type as the editor names it, "NPC_".
     */
    std::string recordTypeOf(const RE::TESForm& base)
    {
        return RE::TESForm::GetFormTypeString(base.GetFormType());
    }

    /**
     * The name the player sees of a reference, without its sorting tag; empty for one with none.
     */
    std::string displayName(RE::TESObjectREFR& reference)
    {
        const auto name = reference.GetDisplayFullName();
        return name ? std::string(cheats_tools::items::withoutTag(f4cf::game::gameTextToUtf8(name))) : std::string();
    }

    /**
     * Whether two references are in the same interior or the same worldspace.
     */
    bool isInOneSpace(const RE::TESObjectREFR& a, const RE::TESObjectREFR& b)
    {
        const auto cellA = a.GetParentCell();
        const auto cellB = b.GetParentCell();
        if (!cellA || !cellB) {
            return false;
        }
        const auto world = f4cf::game::getWorldspace(*cellA);
        return cellA == cellB || (world && world == f4cf::game::getWorldspace(*cellB));
    }

    bool isSpawned(const std::uint32_t formId)
    {
        return g_spawns && std::ranges::any_of(g_spawns->spawns(), [&](const cheats_tools::actors::Spawn& spawn) {
            return std::ranges::contains(spawn.references, formId);
        });
    }

    /**
     * What the game says of a reference that decides whether it needs care. An actor's essential flag counts what is set on
     * it, its record and the quest aliases it fills.
     */
    CareFacts careFactsOf(RE::TESObjectREFR& reference)
    {
        const auto extra = reference.extraList.get();
        const auto actor = reference.As<RE::Actor>();
        return { .essential = actor && actor->GetEssential(false),
            .questObject = extra && extra->HasQuestObjectAlias(),
            .persistent = reference.GetRefPersists(),
            .spawned = isSpawned(reference.formID) };
    }

    /**
     * Makes a reference the pick.
     */
    ActionResult pickReference(RE::TESObjectREFR& reference)
    {
        g_pick = Pick{ .handle = reference.GetHandle(), .formId = reference.formID };
        const auto name = cheats_tools::areas::target::nameOfReference(reference);
        logger::info("Target: picked {} ({:08X})", name, reference.formID);
        auto result = ActionResult::done(common::formatText("target.pick.done", name));
        result.data = { { "formId", std::format("{:08X}", reference.formID) } };
        return result;
    }

    /**
     * Makes the reference of a form ID the pick; refused for none in the game, a deleted one and the player.
     */
    ActionResult pick(const Params& params)
    {
        const auto& text = params.getString(cheats_tools::areas::target::REFERENCE_PARAM);
        const auto formId = cheats_tools::search::formIdQuery(text);
        if (!formId) {
            return ActionResult::refused(common::formatText("target.pick.notFormId", text));
        }
        const auto form = RE::TESForm::GetFormByID(*formId);
        const auto reference = form ? form->As<RE::TESObjectREFR>() : nullptr;
        if (!reference || reference->IsDeleted() || !reference->GetObjectReference()) {
            return ActionResult::refused(common::formatText("target.pick.notFound", std::format("{:08X}", *formId)));
        }
        if (reference == RE::PlayerCharacter::GetSingleton()) {
            return ActionResult::refused(common::text("target.pick.player"));
        }
        return pickReference(*reference);
    }

    /**
     * Has the player point at a reference, which becomes the pick and the console's selection. The land and the cell's
     * merged geometry have none.
     */
    ActionResult point()
    {
        if (!getLoadedPlayer()) {
            return ActionResult::refused(common::text("player.noGame"));
        }
        return cheats_tools::areas::pointing::aim(
            { .thing = true, .waiting = common::text("target.point.waiting"), .press = "pointing.press.pick", .then = [](const cheats_tools::areas::pointing::Aimed& aimed) {
                 const auto reference = aimed.reference;
                 if (!reference || reference->IsDeleted() || !reference->GetObjectReference()) {
                     return ActionResult::refused(common::text("target.point.noReference"));
                 }
                 f4cf::game::console::executeCommand(std::format("prid {:08X}", reference->formID));
                 return pickReference(*reference);
             } });
    }

    ActionResult clearPick()
    {
        const bool picked = cheats_tools::areas::target::pickedReference() != nullptr;
        g_pick.reset();
        return ActionResult::done(common::text(picked ? "target.clear.done" : "target.clear.nothing"));
    }

    /**
     * What the actions change of the pick, for devbench: an actor's life, health and flags, or a thing's lock and owner.
     */
    void readPickState(RE::TESObjectREFR& reference, json& picked)
    {
        if (const auto actor = reference.As<RE::Actor>()) {
            const auto& health = *RE::ActorValue::GetSingleton()->health;
            picked["dead"] = f4cf::game::isDead(*actor);
            picked["health"] = actor->GetActorValue(health);
            picked["maxHealth"] = f4cf::game::getMaxActorValue(*actor, health);
            picked["invulnerable"] = actor->GetGhost();
            return;
        }
        const auto lock = reference.GetLock();
        picked["locked"] = lock && (lock->flags & std::to_underlying(RE::REFR_LOCK::Flags::kLocked)) != 0;
        picked["lockLevel"] = lock ? json(reference.GetLockLevel()) : json(nullptr);
        const auto extra = reference.extraList.get();
        const auto owner = extra ? extra->GetOwner() : nullptr;
        const auto placeOwner = reference.GetOwner();
        picked["owner"] = owner ? json(std::format("{:08X}", owner->formID)) : json(nullptr);
        picked["ownerByPlace"] = placeOwner ? json(std::format("{:08X}", placeOwner->formID)) : json(nullptr);
    }

    std::string_view careId(const Care care)
    {
        switch (care) {
        case Care::QuestCritical:
            return "questCritical";
        case Care::Persistent:
            return "persistent";
        default:
            return "none";
        }
    }
}

namespace cheats_tools::areas::target
{
    /**
     * Registers Pick, Point and Clear. None is a recent run, and only Point is a favorite: a pick is a form ID of this
     * session. Point goes past what is picked already, to what is behind it.
     */
    void registerTargetActions(ActionRegistry& registry, const cheats_tools::actors::SpawnRegistry& spawns)
    {
        g_spawns = &spawns;
        pointing::setPicked([] {
            const auto reference = pickedReference();
            return reference ? reference->formID : 0u;
        });
        registry.add({ .id = POINT,
            .actionClass = ActionClass::ReadOnly,
            .run =
                [](const Params&) {
                    return point();
                },
            .pends = true,
            .recent = false });
        registry.add({ .id = PICK,
            .actionClass = ActionClass::ReadOnly,
            .params = { { .name = REFERENCE_PARAM, .type = ParamType::String } },
            .run = pick,
            .favorite = false,
            .recent = false });
        registry.add({ .id = CLEAR,
            .actionClass = ActionClass::ReadOnly,
            .run =
                [](const Params&) {
                    return clearPick();
                },
            .favorite = false,
            .recent = false });
    }

    /**
     * On a new game and each save load: nothing is picked, as the reference was the world's before.
     */
    void onSessionLoaded()
    {
        g_pick.reset();
    }

    /**
     * Nothing is picked after it, as the pick was deleted.
     */
    void dropPick()
    {
        g_pick.reset();
    }

    /**
     * What is picked; null while nothing is. A pick the game deleted or let go of with its cell is dropped.
     */
    RE::NiPointer<RE::TESObjectREFR> pickedReference()
    {
        if (!g_pick) {
            return nullptr;
        }
        auto reference = g_pick->handle.get();
        if (!reference || reference->formID != g_pick->formId || reference->IsDeleted() || !reference->GetObjectReference()) {
            logger::info("Target: {:08X} is gone, nothing is picked", g_pick->formId);
            g_pick.reset();
            return nullptr;
        }
        return reference;
    }

    /**
     * The care a reference needs, picked or not.
     */
    Care careOfReference(RE::TESObjectREFR& reference)
    {
        return cheats_tools::target::careOf(careFactsOf(reference));
    }

    /**
     * A reference's name as the target bar has it, its base's record type and form ID where it has none.
     */
    std::string nameOfReference(RE::TESObjectREFR& reference)
    {
        const auto base = reference.GetObjectReference();
        return base ? cheats_tools::target::shownName(displayName(reference), recordTypeOf(*base), base->formID) : displayName(reference);
    }

    /**
     * What the target bar shows of the pick, as the game has it now; none while nothing is picked. The distance is only of
     * one that is loaded and in the player's interior or worldspace: the game keeps the 3D of the exterior the player
     * just left, and places in two of them do not compare.
     */
    std::optional<TargetFacts> readTarget()
    {
        const auto reference = pickedReference();
        if (!reference) {
            return std::nullopt;
        }
        const auto base = reference->GetObjectReference();
        const auto care = careFactsOf(*reference);
        auto plugin = f4cf::game::getPluginForm(*reference);
        if (!plugin) {
            plugin = f4cf::game::getPluginForm(*base);
        }
        TargetFacts facts{ .formId = reference->formID,
            .baseId = base->formID,
            .name = nameOfReference(*reference),
            .plugin = plugin ? plugin->plugin : std::string(),
            .actor = reference->As<RE::Actor>() != nullptr,
            .spawned = care.spawned,
            .disabled = reference->IsDisabled(),
            .care = cheats_tools::target::careOf(care) };
        if (const auto player = getLoadedPlayer(); player && reference->Get3D() && isInOneSpace(*reference, *player)) {
            facts.meters = reference->GetPosition().GetDistance(player->GetPosition()) / UNITS_PER_METER;
        }
        return facts;
    }

    /**
     * The references within the range's last stop of the player, disabled ones too, in no order; none while the player is
     * not loaded. A deleted one is left out, as nothing can be done with it.
     */
    std::optional<std::vector<NearbyRecord>> scanNearby()
    {
        const auto player = getLoadedPlayer();
        if (!player || !player->GetParentCell()) {
            return std::nullopt;
        }
        const auto start = std::chrono::steady_clock::now();
        const auto nearby = f4cf::game::findReferencesNear(player->GetPosition(), static_cast<float>(WITHIN_STOPS.back()) * UNITS_PER_METER);
        std::vector<NearbyRecord> records;
        records.reserve(nearby.size());
        for (const auto& [reference, distance] : nearby) {
            const auto base = reference->GetObjectReference();
            if (!base || reference->IsDeleted()) {
                continue;
            }
            records.push_back({ .formId = reference->formID,
                .baseId = base->formID,
                .recordType = recordTypeOf(*base),
                .name = displayName(*reference),
                .meters = distance / UNITS_PER_METER,
                .disabled = reference->IsDisabled() });
        }
        g_scanMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        return records;
    }

    /**
     * Outlines the pick in the world for this frame with its box (boxOfReference), in the panel's accent of a pick, seen
     * through walls and under the panels. Nothing while it is disabled, or on flat, which has no overlay to draw on.
     */
    void drawOutline()
    {
#ifdef ENABLE_FALLOUT_VR
        const auto reference = pickedReference();
        if (!reference || reference->IsDisabled()) {
            return;
        }
        constexpr auto accent = theme::color::ACCENT;
        const auto color = debug::Color::rgba(static_cast<std::uint8_t>(accent >> IM_COL32_R_SHIFT & 0xFF),
            static_cast<std::uint8_t>(accent >> IM_COL32_G_SHIFT & 0xFF),
            static_cast<std::uint8_t>(accent >> IM_COL32_B_SHIFT & 0xFF));
        const auto layer = debug::dd().layerScope(debug::Layer::UnderPanels);
        const auto box = boxOfReference(*reference);
        debug::dd().boxObb(box.transform, box.halfSize, false, color);
#endif
    }

    /**
     * For devbench's `target`: the pick as the game has it, and with `nearby` the references near the player that the
     * page would list for a kinds filter, a range and a query.
     */
    json readTargetQuery(const json& args)
    {
        json answer{ { "picked", nullptr } };
        if (const auto facts = readTarget()) {
            const auto reference = pickedReference();
            const auto care = careFactsOf(*reference);
            const auto position = reference->GetPosition();
            answer["picked"] = { { "formId", std::format("{:08X}", facts->formId) },
                { "base", std::format("{:08X}", facts->baseId) },
                { "recordType", recordTypeOf(*reference->GetObjectReference()) },
                { "name", facts->name },
                { "plugin", facts->plugin },
                { "actor", facts->actor },
                { "spawned", facts->spawned },
                { "disabled", facts->disabled },
                { "loaded", reference->Get3D() != nullptr },
                { "meters", facts->meters ? json(*facts->meters) : json(nullptr) },
                { "position", { position.x, position.y, position.z } },
                { "care", careId(facts->care) },
                { "essential", care.essential },
                { "questObject", care.questObject },
                { "persistent", care.persistent } };
            readPickState(*reference, answer["picked"]);
        }
        if (tool::flagArg(args, "inspect")) {
            answer["inspect"] = json::object();
            for (const auto& section : inspectTarget().value_or(std::vector<cheats_tools::target::InspectSection>())) {
                auto& lines = answer["inspect"][section.id] = json::array();
                for (const auto& line : section.lines) {
                    lines.push_back({ { "id", line.id }, { "value", line.value }, { "note", line.note } });
                }
            }
        }
        if (tool::flagArg(args, "scripts")) {
            const auto reference = pickedReference();
            answer["scripts"] = reference ? scripts::scriptsJson(*reference) : json(nullptr);
        }
        if (!tool::flagArg(args, "nearby")) {
            return answer;
        }
        auto records = scanNearby();
        if (!records) {
            answer["nearby"] = nullptr;
            return answer;
        }
        const cheats_tools::target::NearbyList list(std::move(*records));
        const auto kindsId = tool::textArg(args, "kinds", debugviews::kindsFilterId(debugviews::KindsFilter::All));
        const auto kinds = debugviews::kindsFilterOf(kindsId);
        if (!kinds) {
            throw std::invalid_argument(std::format("no kinds {}: all, allButStatics, actors, items, doorsAndContainers, activatorsAndFurniture or statics", kindsId));
        }
        tool::LimitedList references(args, MAX_LIMIT);
        const auto places = list.find(
            { .kinds = *kinds, .within = static_cast<int>(tool::numberArg(args, "within").value_or(WITHIN_STOPS.back())), .disabledToo = !tool::flagArg(args, "enabledOnly") },
            search::SearchQuery(tool::textArg(args, "query", "")));
        for (const auto place : places) {
            if (!references.takes()) {
                continue;
            }
            const auto& reference = list.references()[place];
            references.add({ { "formId", std::format("{:08X}", reference.record.formId) },
                { "base", std::format("{:08X}", reference.record.baseId) },
                { "recordType", reference.record.recordType },
                { "kind", debugviews::kindId(reference.kind) },
                { "name", reference.label },
                { "meters", reference.record.meters },
                { "disabled", reference.record.disabled } });
        }
        answer["nearby"] = { { "all", list.references().size() }, { "total", references.total() }, { "scanMs", g_scanMs }, { "references", std::move(references).entries() } };
        return answer;
    }
}
