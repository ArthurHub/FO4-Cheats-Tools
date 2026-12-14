#include "HitReadout.h"

#include <atomic>
#include <chrono>
#include <format>
#include <mutex>
#include <vector>

#include "Config.h"
#include "core/common/Texts.h"
#include "items/GameText.h"
#include "items/ItemIndex.h"

#ifdef ENABLE_FALLOUT_VR
#include "vr/debug/DebugDraw.h"
#include "vr/game/VRPlayerNodes.h"
#endif

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::debugviews;
    using cheats_tools::areas::developer::debugviews::DAMAGE;

    // the height of a billboard label's capitals per unit of distance at size 1, as the framework's overlay lays it out
    constexpr float LABEL_HEIGHT_PER_DISTANCE = 0.0056f;

    /**
     * A hit as the sink saw it, kept for the next frame: the hit's data, and the attacker, the target and the weapon,
     * whose names are read on the game thread.
     */
    struct PendingHit
    {
        Hit hit;
        RE::ObjectRefHandle attacker;
        RE::ObjectRefHandle target;
        const RE::TESForm* weapon = nullptr;
    };

    // set on the game thread, read by the sink on the threads the game raises hits on
    std::atomic_bool g_on = false;
    HitLog g_log;

    std::mutex g_pendingLock;
    std::vector<PendingHit> g_pending;

    double nowSeconds()
    {
        return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    /**
     * The readout's sink: a hit on an actor that the player dealt or took, kept for the next frame while the readout is
     * on. The game raises the event on its worker threads before it fills the event's target and cause, so the target
     * and attacker are the hit data's handles, which it fills first; a hit on what is not an actor (a car, a sign) has no
     * target there and is left out. It reads only the event.
     */
    class HitSink : public RE::BSTEventSink<RE::TESHitEvent>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(const RE::TESHitEvent& event, RE::BSTEventSource<RE::TESHitEvent>*) override
        {
            if (!g_on) {
                return RE::BSEventNotifyControl::kContinue;
            }
            const auto& data = event.hitData;
            const auto target = data.target.get();
            if (!target) {
                return RE::BSEventNotifyControl::kContinue;
            }
            const auto player = RE::PlayerCharacter::GetSingleton();
            const auto aggressor = data.aggressor.get();
            const RE::TESObjectREFR* attacker = aggressor ? static_cast<RE::TESObjectREFR*>(aggressor.get()) : event.cause.get();
            const bool dealt = player && attacker == player;
            const bool taken = player && target.get() == player;
            if (!dealt && !taken) {
                return RE::BSEventNotifyControl::kContinue;
            }
            const auto& at = data.impactData.location;
            const bool hasLocation = at.x != 0.0f || at.y != 0.0f || at.z != 0.0f;
            const auto& targetAt = target->data.location;
            const auto weapon = data.weapon.object;
            Hit hit{ .attacker = attacker ? attacker->formID : 0,
                .target = target->formID,
                .dealt = dealt,
                .taken = taken,
                .hasData = event.usesHitData,
                .health = data.healthDamage,
                .total = data.totalDamage,
                .resisted = data.resistedPhysicalDamage + data.resistedTypedDamage,
                .blocked = data.percentBlocked,
                .physical = data.physicalDamage,
                .limbDamage = data.targetedLimbDamage,
                .criticalMult = data.criticalDamageMult,
                .sneakMult = data.sneakAttackBonus,
                .weapon = weapon ? weapon->formID : 0,
                .limb = static_cast<int>(static_cast<std::int32_t>(data.damageLimb.underlying())),
                .critical = data.flags.all(RE::HitData::Flag::kCritical),
                .sneak = data.flags.all(RE::HitData::Flag::kSneakAttack),
                .x = hasLocation ? at.x : targetAt.x,
                .y = hasLocation ? at.y : targetAt.y,
                .z = hasLocation ? at.z : targetAt.z + 60.0f,
                .time = nowSeconds() };
            if (data.damageTypes) {
                for (const auto& [type, value] : *data.damageTypes) {
                    if (type) {
                        hit.damageTypes.emplace_back(type->GetFormEditorID());
                    }
                }
            }
            std::scoped_lock lock(g_pendingLock);
            g_pending.push_back({ .hit = std::move(hit),
                .attacker = attacker ? const_cast<RE::TESObjectREFR*>(attacker)->GetHandle() : RE::ObjectRefHandle(),
                .target = target->GetHandle(),
                .weapon = weapon });
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    HitSink g_sink;

    std::string nameOf(const RE::ObjectRefHandle& handle)
    {
        const auto ref = handle.get();
        const auto name = ref ? ref->GetDisplayFullName() : nullptr;
        return name ? cheats_tools::items::gameTextToUtf8(name) : std::string();
    }

    /**
     * A limb's name as the readout says it, empty for none.
     */
    std::string limbText(const int limb)
    {
        const auto id = limbId(limb);
        return id.empty() ? std::string() : common::text(std::format("debug.limb.{}", id));
    }

    /**
     * What a hit's label says under its damage: the limb, a critical and a sneak attack.
     */
    std::string tagsText(const Hit& hit, const bool withLimb)
    {
        std::vector<std::string> tags;
        if (withLimb) {
            if (auto limb = limbText(hit.limb); !limb.empty()) {
                tags.push_back(std::move(limb));
            }
        }
        if (hit.critical) {
            tags.push_back(common::text("debug.hit.crit"));
        }
        if (hit.sneak) {
            tags.push_back(common::text("debug.hit.sneak"));
        }
        std::string text;
        for (const auto& tag : tags) {
            text += text.empty() ? tag : " · " + tag;
        }
        return text;
    }

    std::string damageNumber(const float value)
    {
        return std::format("{}", static_cast<int>(std::lround(value)));
    }

#ifdef ENABLE_FALLOUT_VR
    /**
     * Shows a hit the player dealt where it landed, for the config's seconds at its size: its damage ("96 · 8 hits"), in
     * amber for a critical, and under it the limb and tags. The second line is set below by the first's height at the distance it is
     * seen from, as the overlay keeps a label's apparent size.
     */
    void showLabel(const Hit& hit)
    {
        const RE::NiPoint3 at(hit.x, hit.y, hit.z);
        const auto color = hit.critical ? debug::Color::rgba(255, 191, 51) : debug::colors::White;
        const auto damage = hit.count > 1 ? common::formatText("debug.hit.labelMerged", damageNumber(hit.health), hit.count) : damageNumber(hit.health);
        auto& dd = debug::dd();
        // under the panel, which stays readable over a hit behind it
        const auto layer = dd.layerScope(debug::Layer::UnderPanels);
        const float size = cheats_tools::g_config.damageSize;
        const float seconds = cheats_tools::g_config.damageSeconds;
        dd.label(damage, at, color, size, seconds);
        const auto tags = tagsText(hit, true);
        if (tags.empty()) {
            return;
        }
        float distance = 200.0f;
        if (const auto nodes = f4cf::game::getVRPlayerNodes(); nodes && nodes->hmdNode) {
            const auto toEye = nodes->hmdNode->world.translate - at;
            distance = std::sqrt(toEye.x * toEye.x + toEye.y * toEye.y + toEye.z * toEye.z);
        }
        const float lineHeight = distance * LABEL_HEIGHT_PER_DISTANCE * size * 1.5f;
        dd.label(tags, at - RE::NiPoint3(0.0f, 0.0f, lineHeight), color, size * 0.8f, seconds);
    }
#endif

    /**
     * Takes the hits the sink kept into the log, with the names read now, and shows each hit the player dealt once no
     * more pellets can join it.
     */
    void takePendingHits()
    {
        std::vector<PendingHit> pending;
        {
            std::scoped_lock lock(g_pendingLock);
            pending.swap(g_pending);
        }
        for (auto& [hit, attacker, target, weapon] : pending) {
            hit.attackerName = nameOf(attacker);
            hit.targetName = nameOf(target);
            // without an item-sorting mod's tag ("[Grenade] Molotov Cocktail"), as the item lists show names
            hit.weaponName = weapon ? std::string(cheats_tools::items::withoutTag(cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*weapon)))) : std::string();
            g_log.add(std::move(hit));
        }
        const double now = nowSeconds();
        for (auto& hit : g_log.hits()) {
            if (hit.labelShown || !mergeWindowClosed(hit, now)) {
                continue;
            }
            hit.labelShown = true;
#ifdef ENABLE_FALLOUT_VR
            if (hit.dealt) {
                showLabel(hit);
            }
#endif
        }
    }

    /**
     * Turns the readout on or off. The sink is registered the first time it turns on, so the game's hits call nothing of
     * the mod's until the readout is used, and it stays registered after, keeping nothing while off.
     */
    void turn(const bool on)
    {
        static bool registered = false;
        if (on && !registered) {
            RE::TESHitEvent::GetEventSource()->RegisterSink(&g_sink);
            registered = true;
        }
        g_on = on;
        if (!on) {
            std::scoped_lock lock(g_pendingLock);
            g_pending.clear();
        }
        logger::info("Debug views: {} {}", DAMAGE, on ? "on" : "off");
    }

    ActionResult switched(const bool on)
    {
        auto result = ActionResult::done(common::formatText(on ? "debug.on" : "debug.off", common::text(std::string("action.") + DAMAGE)));
        result.data = { { "on", on } };
        return result;
    }
}

namespace cheats_tools::areas::developer::debugviews
{
    /**
     * Registers the damage readout's switch: on, each hit the player deals or takes goes under Last hits, and in VR one
     * dealt shows its damage where it lands.
     */
    void registerHitReadout(ActionRegistry& registry)
    {
        registry.add({ .id = DAMAGE,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [](const Params& params) {
                    const bool on = params.getBool("on");
                    if (on && !RE::PlayerCharacter::GetSingleton()) {
                        return ActionResult::refused(common::text("player.noGame"));
                    }
                    turn(on);
                    return switched(on);
                },
            .isOn =
                [] {
                    return g_on.load();
                },
            .turnOff =
                [] {
                    turn(false);
                    return switched(false);
                } });
    }

    /**
     * Each frame while the readout is on: the hits since the last frame taken into Last hits, their labels shown.
     */
    void onHitReadoutFrameUpdate()
    {
        if (g_on) {
            takePendingHits();
        }
    }

    /**
     * On a new game and each save load: the readout off and Last hits empty, a checkpoint the panel loaded too, which
     * turns the readout on again. A readout that is off is left alone, so a load logs nothing for it.
     */
    void onHitReadoutSessionLoaded()
    {
        if (g_on) {
            turn(false);
        }
        g_log.clear();
    }

    /**
     * Last hits, the newest first.
     */
    std::deque<Hit> lastHits()
    {
        return g_log.hits();
    }

    /**
     * Who a hit was on and where: "Raider Waster, head", "You, left arm"; the name alone with no limb.
     */
    std::string hitWho(const Hit& hit)
    {
        const auto who = hit.taken ? common::text("debug.hit.you") : (hit.targetName.empty() ? std::format("{:08X}", hit.target) : hit.targetName);
        const auto limb = limbText(hit.limb);
        return limb.empty() ? who : common::formatText("debug.hit.where", who, limb);
    }

    /**
     * A hit's damage as Last hits says it: "34 of 41 · 7 resisted · 25% blocked · crit", with "8 hits" for a shot's
     * pellets; "no hit data" for a hit that carries none.
     */
    std::string hitDamage(const Hit& hit)
    {
        if (!hit.hasData) {
            return common::text("debug.hit.noData");
        }
        std::string text = common::formatText("debug.hit.ofTotal", damageNumber(hit.health), damageNumber(hit.total));
        if (hit.resisted >= 0.5f) {
            text += " · " + common::formatText("debug.hit.resisted", damageNumber(hit.resisted));
        }
        if (hit.blocked > 0.005f) {
            text += " · " + common::formatText("debug.hit.blocked", static_cast<int>(std::lround(hit.blocked * 100.0f)));
        }
        if (const auto tags = tagsText(hit, false); !tags.empty()) {
            text += " · " + tags;
        }
        if (hit.count > 1) {
            text += " · " + common::formatText("debug.hit.count", hit.count);
        }
        return text;
    }

    /**
     * What else Last hits says of a hit, under its damage: the weapon (its record's name, as the hit data has no
     * instance), the physical part of the damage and the rest by its damage types ("14 energy"; "typed" where the hit
     * data names none; the types alone where the total leaves none, as under god mode), the damage to the limb, and a critical's
     * and a sneak attack's multipliers ("Laser Musket · 4 physical, 12 energy · limb 9 · crit ×2"); empty for a hit with
     * no hit data.
     */
    std::string hitDetail(const Hit& hit)
    {
        if (!hit.hasData) {
            return {};
        }
        const auto multiplier = [](const float value) {
            return std::format("{:g}", std::round(value * 100.0f) / 100.0f);
        };
        std::vector<std::string> parts;
        if (!hit.weaponName.empty()) {
            parts.push_back(hit.weaponName);
        }
        std::vector<std::string> damage;
        if (hit.physical >= 0.5f) {
            damage.push_back(common::formatText("debug.hit.physical", damageNumber(hit.physical)));
        }
        std::string types;
        for (const auto& type : hit.damageTypes) {
            const auto key = "damageType." + damageTypeId(type);
            const auto name = common::Texts::get().has(key) ? common::text(key) : type;
            types += types.empty() ? name : " " + common::formatText("debug.hit.and", name);
        }
        // the typed part is the total less the physical; with none left (god mode takes the total), the types alone
        if (const float typed = hit.total - hit.physical; typed >= 0.5f) {
            damage.push_back(common::formatText("debug.hit.typed", damageNumber(typed), types.empty() ? common::text("debug.hit.typedNone") : types));
        } else if (!types.empty()) {
            damage.push_back(types);
        }
        if (!damage.empty()) {
            std::string text;
            for (const auto& part : damage) {
                text += text.empty() ? part : ", " + part;
            }
            parts.push_back(std::move(text));
        }
        if (hit.limbDamage >= 0.5f) {
            parts.push_back(common::formatText("debug.hit.limbDamage", damageNumber(hit.limbDamage)));
        }
        if (hit.critical) {
            parts.push_back(common::formatText("debug.hit.criticalMult", multiplier(hit.criticalMult)));
        }
        if (hit.sneak) {
            parts.push_back(common::formatText("debug.hit.sneakMult", multiplier(hit.sneakMult)));
        }
        std::string text;
        for (const auto& part : parts) {
            text += text.empty() ? part : " · " + part;
        }
        return text;
    }

    /**
     * For devbench's `debugviews`: the readout on, and Last hits as the page shows them, with their numbers.
     */
    json readHitReadout()
    {
        json hits = json::array();
        for (const auto& hit : g_log.hits()) {
            hits.push_back({ { "who", hitWho(hit) },
                { "damage", hitDamage(hit) },
                { "attacker", std::format("{:08X}", hit.attacker) },
                { "attackerName", hit.attackerName },
                { "target", std::format("{:08X}", hit.target) },
                { "dealt", hit.dealt },
                { "taken", hit.taken },
                { "health", hit.health },
                { "total", hit.total },
                { "resisted", hit.resisted },
                { "blocked", hit.blocked },
                { "physical", hit.physical },
                { "limbDamage", hit.limbDamage },
                { "criticalMult", hit.criticalMult },
                { "sneakMult", hit.sneakMult },
                { "weapon", std::format("{:08X}", hit.weapon) },
                { "weaponName", hit.weaponName },
                { "detail", hitDetail(hit) },
                { "limb", hit.limb },
                { "critical", hit.critical },
                { "sneak", hit.sneak },
                { "count", hit.count },
                { "position", json::array({ hit.x, hit.y, hit.z }) },
                { "labelShown", hit.labelShown } });
        }
        return { { "on", g_on.load() }, { "hits", hits } };
    }
}
