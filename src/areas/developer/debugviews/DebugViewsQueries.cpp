#include "DebugViewsQueries.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <format>
#include <mutex>

#include "DebugViewsActions.h"
#include "HitReadout.h"
#include "core/game/GameText.h"
#include "core/game/Places.h"
#include "tool/DevBenchTool.h"
#include "tool/QueryArgs.h"

using json = nlohmann::json;

namespace
{
    // game units in a meter, as the panel's distances count them
    constexpr float UNITS_PER_METER = 70.0f;

    // the hits the raw watch keeps, the newest last
    constexpr std::size_t WATCHED_HITS = 40;

    /**
     * One hit event as the game sent it, for devbench's raw watch: the event's fields, the target's health as the
     * event came and on the next frame, and the hit data's bytes from its damage on.
     */
    struct WatchedHit
    {
        std::uint64_t frame = 0;
        bool usesHitData = false;
        RE::ObjectRefHandle target;
        std::uint32_t targetId = 0;
        // whether the event's own target and cause were set as the sink ran: the game fills them after it raises the
        // event, so a sink called early sees them empty
        bool eventTargetSet = false;
        bool eventCauseSet = false;
        std::uint32_t causeId = 0;
        std::uint32_t aggressorId = 0;
        std::uint32_t sourceFormId = 0;
        std::uint32_t projectileFormId = 0;
        std::uint32_t weaponId = 0;
        float healthDamage = 0.0f;
        float totalDamage = 0.0f;
        float physicalDamage = 0.0f;
        float targetedLimbDamage = 0.0f;
        float percentBlocked = 0.0f;
        float resistedPhysicalDamage = 0.0f;
        float resistedTypedDamage = 0.0f;
        float sneakAttackBonus = 0.0f;
        float criticalDamageMult = 0.0f;
        std::uint32_t flags = 0;
        std::int32_t damageLimb = 0;
        RE::NiPoint3 location;
        RE::NiPoint3 targetPosition;
        std::optional<float> healthAtEvent;
        std::optional<float> healthAfter;
        bool afterRead = false;
        std::string raw;
        // the hit data's damage types: each its form, editor ID and value read as an integer and as a float
        nlohmann::json damageTypes = nlohmann::json::array();
        // the hit data's hit and critical effects, the spells the hit applies: each its form, editor ID and name
        nlohmann::json hitEffect;
        nlohmann::json criticalEffect;
    };

    std::mutex g_watchLock;
    // set on the game thread, read by the sink on the threads the game raises hits on
    std::atomic_bool g_watching = false;
    // whether the hit watch's sink is registered, from the first watch on: the frame counter runs only from then
    std::atomic_bool g_watchRegistered = false;
    std::deque<WatchedHit> g_hits;
    std::uint64_t g_frame = 0;

    std::string hex(const std::uint32_t value)
    {
        return std::format("{:08X}", value);
    }

    std::string nameOf(RE::TESObjectREFR* ref)
    {
        const auto name = ref ? ref->GetDisplayFullName() : nullptr;
        return name ? f4cf::game::gameTextToUtf8(name) : std::string();
    }

    std::optional<float> healthOf(RE::TESObjectREFR* ref)
    {
        const auto actor = ref ? ref->As<RE::Actor>() : nullptr;
        const auto health = RE::ActorValue::GetSingleton()->health;
        if (!actor || !health) {
            return std::nullopt;
        }
        return actor->GetActorValue(*health);
    }

    /**
     * The hit data's bytes from 0x88 (the damage types) to its end, as hex words, to check its layout on this game.
     */
    std::string rawHitData(const RE::HitData& data)
    {
        std::string text;
        const auto bytes = reinterpret_cast<const std::uint8_t*>(&data);
        for (std::size_t offset = 0x88; offset < sizeof(RE::HitData); offset += 4) {
            std::uint32_t word;
            std::memcpy(&word, bytes + offset, sizeof(word));
            text += std::format("{:02X}:{:08X} ", offset, word);
        }
        return text;
    }

    /**
     * The raw watch's sink: each hit event recorded while the watch is on. The target is the hit data's, which the game
     * fills before it raises the event, else the event's own (a hit on what is not an actor has no actor target), which
     * it may not have filled yet; whether the event's target and cause were set is recorded too.
     */
    class HitWatchSink : public RE::BSTEventSink<RE::TESHitEvent>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent& event, RE::BSTEventSource<RE::TESHitEvent>*) override
        {
            if (!g_watching) {
                return RE::BSEventNotifyControl::kContinue;
            }
            std::scoped_lock lock(g_watchLock);
            const auto& data = event.hitData;
            const auto aggressor = data.aggressor.get();
            const auto actorTarget = data.target.get();
            RE::TESObjectREFR* const target = actorTarget ? actorTarget.get() : event.target.get();
            WatchedHit hit{ .frame = g_frame,
                .usesHitData = event.usesHitData,
                .target = target ? target->GetHandle() : RE::ObjectRefHandle(),
                .targetId = target ? target->formID : 0,
                .eventTargetSet = event.target != nullptr,
                .eventCauseSet = event.cause != nullptr,
                .causeId = event.cause ? event.cause->formID : 0,
                .aggressorId = aggressor ? aggressor->formID : 0,
                .sourceFormId = event.sourceFormID,
                .projectileFormId = event.projectileFormID,
                .weaponId = data.weapon.object ? data.weapon.object->formID : 0,
                .healthDamage = data.healthDamage,
                .totalDamage = data.totalDamage,
                .physicalDamage = data.physicalDamage,
                .targetedLimbDamage = data.targetedLimbDamage,
                .percentBlocked = data.percentBlocked,
                .resistedPhysicalDamage = data.resistedPhysicalDamage,
                .resistedTypedDamage = data.resistedTypedDamage,
                .sneakAttackBonus = data.sneakAttackBonus,
                .criticalDamageMult = data.criticalDamageMult,
                .flags = data.flags.underlying(),
                .damageLimb = static_cast<std::int32_t>(data.damageLimb.underlying()),
                .location = { data.impactData.location.x, data.impactData.location.y, data.impactData.location.z },
                .targetPosition = target ? target->data.location : RE::NiPoint3(),
                .healthAtEvent = healthOf(target),
                .raw = rawHitData(data) };
            const auto spell = [](const RE::SpellItem* item) -> nlohmann::json {
                if (!item) {
                    return nullptr;
                }
                return { { "form", hex(item->formID) }, { "editorId", item->GetFormEditorID() }, { "name", std::string(RE::TESFullName::GetFullName(*item)) } };
            };
            hit.hitEffect = spell(data.hitEffect);
            hit.criticalEffect = spell(data.criticalEffect);
            if (data.damageTypes) {
                for (const auto& [type, value] : *data.damageTypes) {
                    hit.damageTypes.push_back({ { "form", type ? hex(type->formID) : "" },
                        { "editorId", type ? std::string(type->GetFormEditorID()) : "" },
                        { "asInt", value.i },
                        { "asFloat", value.f } });
                }
            }
            g_hits.push_back(std::move(hit));
            while (g_hits.size() > WATCHED_HITS) {
                g_hits.pop_front();
            }
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    HitWatchSink g_hitWatchSink;

    json point(const RE::NiPoint3& p)
    {
        return json::array({ p.x, p.y, p.z });
    }

    json optionalFloat(const std::optional<float>& value)
    {
        return value ? json(*value) : json();
    }

    /**
     * A reference near the player as the game has it, for the raw scan: its form, base, name, distance, state, 3D and
     * the base's object bounds.
     */
    json referenceJson(RE::TESObjectREFR& ref, const float distance)
    {
        const auto base = ref.GetObjectReference();
        const auto node = ref.Get3D();
        json entry{ { "formId", hex(ref.formID) },
            { "base", base ? hex(base->formID) : "" },
            { "type", base ? RE::TESForm::GetFormTypeString(base->GetFormType()) : "" },
            { "name", nameOf(&ref) },
            { "meters", distance / UNITS_PER_METER },
            { "disabled", ref.IsDisabled() },
            { "deleted", ref.IsDeleted() },
            { "position", point(ref.data.location) },
            { "angle", point(ref.data.angle) },
            { "has3D", node != nullptr } };
        if (node) {
            entry["hidden"] = node->GetAppCulled();
            entry["nodeName"] = node->name.c_str() ? node->name.c_str() : "";
            entry["worldScale"] = node->world.scale;
            entry["worldBound"] = { { "center", point(node->worldBound.center) }, { "radius", node->worldBound.fRadius } };
        }
        if (base) {
            const auto& b = base->boundData;
            entry["bounds"] = { { "min", json::array({ b.boundMin.x, b.boundMin.y, b.boundMin.z }) }, { "max", json::array({ b.boundMax.x, b.boundMax.y, b.boundMax.z }) } };
        }
        return entry;
    }

    /**
     * The raw scan: every reference of the loaded cells within the range, nearest first, up to the limit, with counts
     * by record type and what the scan cost.
     */
    json readReferences(const json& args)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->GetParentCell()) {
            return { { "error", "no game loaded" } };
        }
        float within = 10.0f;
        if (const auto found = args.find("within"); found != args.end() && found->is_number()) {
            within = found->get<float>();
        }
        const auto start = std::chrono::steady_clock::now();
        auto references = f4cf::game::findReferencesNear(player->data.location, within * UNITS_PER_METER);
        const double scanMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        const auto cells = f4cf::game::getCellsAroundPlayer();
        std::size_t walked = 0;
        for (const auto cell : cells) {
            walked += cell->references.size();
        }
        std::ranges::sort(references, {}, &f4cf::game::NearbyReference::distance);
        const auto limit = cheats_tools::tool::limitArg(args, 1000);
        json list = json::array();
        std::map<std::string, int> types;
        for (const auto& [ref, distance] : references) {
            const auto base = ref->GetObjectReference();
            ++types[base ? RE::TESForm::GetFormTypeString(base->GetFormType()) : "?"];
            if (list.size() < limit) {
                list.push_back(referenceJson(*ref, distance));
            }
        }
        return { { "within", within },
            { "found", references.size() },
            { "cells", cells.size() },
            { "walked", walked },
            { "scanMs", scanMs },
            { "types", types },
            { "references", list } };
    }

    /**
     * The raw watch's hits, the newest first.
     */
    json readHits()
    {
        std::scoped_lock lock(g_watchLock);
        json hits = json::array();
        for (auto it = g_hits.rbegin(); it != g_hits.rend(); ++it) {
            const auto& hit = *it;
            const auto target = RE::TESForm::GetFormByID<RE::TESObjectREFR>(hit.targetId);
            const auto aggressor = RE::TESForm::GetFormByID<RE::TESObjectREFR>(hit.aggressorId);
            hits.push_back({ { "frame", hit.frame },
                { "usesHitData", hit.usesHitData },
                { "target", hex(hit.targetId) },
                { "targetName", nameOf(target) },
                { "eventTargetSet", hit.eventTargetSet },
                { "eventCauseSet", hit.eventCauseSet },
                { "cause", hex(hit.causeId) },
                { "aggressor", hex(hit.aggressorId) },
                { "aggressorName", nameOf(aggressor) },
                { "source", hex(hit.sourceFormId) },
                { "projectile", hex(hit.projectileFormId) },
                { "weapon", hex(hit.weaponId) },
                { "healthDamage", hit.healthDamage },
                { "totalDamage", hit.totalDamage },
                { "physicalDamage", hit.physicalDamage },
                { "targetedLimbDamage", hit.targetedLimbDamage },
                { "percentBlocked", hit.percentBlocked },
                { "resistedPhysicalDamage", hit.resistedPhysicalDamage },
                { "resistedTypedDamage", hit.resistedTypedDamage },
                { "sneakAttackBonus", hit.sneakAttackBonus },
                { "criticalDamageMult", hit.criticalDamageMult },
                { "flags", std::format("{:08X}", hit.flags) },
                { "damageLimb", hit.damageLimb },
                { "location", point(hit.location) },
                { "targetPosition", point(hit.targetPosition) },
                { "healthAtEvent", optionalFloat(hit.healthAtEvent) },
                { "healthAfter", optionalFloat(hit.healthAfter) },
                { "raw", hit.raw },
                { "damageTypes", hit.damageTypes },
                { "hitEffect", hit.hitEffect },
                { "criticalEffect", hit.criticalEffect } });
        }
        return { { "watching", g_watching.load() }, { "hits", hits } };
    }
}

namespace cheats_tools::areas::developer::debugviews
{
    /**
     * devbench's `debugviews`: the references near the player and the hits, as the game has them.
     */
    void addDebugViewsQuery(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "debugviews",
            .summary = "debugviews reads the references near the player and the hits the game reports",
            .description =
                "the references near the player and the hits the game reports. views: the world views on (bounds, axes, names), kinds, "
                "within (meters), overlayEnabled (the framework's debug draw), inRange (how many passed Kinds and Within), scanMs and drawn "
                "(each its formId, label and kind). readout: the damage readout on (on), Hits you take on (takenOn) and Last hits, newest first, each who, damage (as the page "
                "says them), attacker, target, dealt, taken, health, total, resisted (the three with the difficulty and the body part's multiplier in them), partMult "
                "(the race's for the part hit), blocked, physical and typed (each kind "
                "and amount; both before resistance), difficultyMult, limb, "
                "critical, sneak, count (hits merged), "
                "position, labelShown, lost (the health the target lost by it, null before it comes), killed, effect (health lost with no hit: fire, poison, bleeding) and seconds "
                "(an effect's length). references: true scans the loaded cells for the references "
                "within within meters (10 by default), nearest first: found, cells, walked (references looked at), scanMs, types (how many of "
                "each record type) and references, each its formId, base, type, name, meters, disabled, deleted, position, angle, has3D, "
                "hidden, nodeName, worldScale, worldBound and bounds (the base's object bounds). watch: true records every hit event from now "
                "on, false stops; hits: true lists those recorded, newest first, each the event's fields, the hit data's damage, flags and "
                "limb, the target (the hit data's actor, else the event's own) and whether the event's own target and cause were set as it "
                "came (eventTargetSet, eventCauseSet: the game fills them late), the target's health as the event came (healthAtEvent) and on "
                "the next frame (healthAfter), damageTypes (each its form, editorId and value), hitEffect and criticalEffect (the spells the hit applies, null for "
                "none) and raw (the hit data's words from 0x88)",
            .arguments = { { "references", { { "type", "boolean" }, { "description", "debugviews: true scans the references near the player" } } },
                { "within", { { "type", "number" }, { "description", "debugviews: the range of the scan in meters, 10 by default" } } },
                { "watch", { { "type", "boolean" }, { "description", "debugviews: true records every hit event from now on, false stops" } } },
                { "hits", { { "type", "boolean" }, { "description", "debugviews: true lists the hits recorded" } } },
                { "limit", { { "type", "integer" }, { "description", "debugviews: the most references to list, 50 by default, up to 1000" } } } },
            .handler = [](const json& args) {
                return readDebugViews(args);
            } });
    }

    /**
     * Each frame once a watch has started: the target's health read on the frame after each hit recorded. Before, no
     * hit is recorded, and the lock is not taken.
     */
    void onDebugViewsFrameUpdate()
    {
        if (!g_watchRegistered.load(std::memory_order_relaxed)) {
            return;
        }
        std::scoped_lock lock(g_watchLock);
        ++g_frame;
        for (auto& hit : g_hits) {
            if (!hit.afterRead && hit.frame < g_frame) {
                hit.healthAfter = healthOf(hit.target.get().get());
                hit.afterRead = true;
            }
        }
    }

    /**
     * On a new game and each save load: the recorded hits dropped.
     */
    void onDebugViewsSessionLoaded()
    {
        std::scoped_lock lock(g_watchLock);
        g_hits.clear();
    }

    /**
     * devbench's `debugviews` answer for its arguments.
     */
    json readDebugViews(const json& args)
    {
        json answer{ { "views", readReferenceViews() }, { "readout", readHitReadout() } };
        if (const auto watch = args.find("watch"); watch != args.end() && watch->is_boolean()) {
            if (watch->get<bool>() && !g_watchRegistered) {
                // registered the first time a watch starts, so the game's hits call nothing of it before
                RE::TESHitEvent::GetEventSource()->RegisterSink(&g_hitWatchSink);
                g_watchRegistered = true;
            }
            std::scoped_lock lock(g_watchLock);
            g_watching = watch->get<bool>();
            if (g_watching) {
                g_hits.clear();
            }
            answer["watching"] = g_watching.load();
        }
        if (tool::flagArg(args, "references")) {
            answer["references"] = readReferences(args);
        }
        if (tool::flagArg(args, "hits")) {
            answer["hits"] = readHits();
        }
        return answer;
    }
}
