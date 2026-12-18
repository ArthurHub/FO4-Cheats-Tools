#include "HitReadout.h"

#include <atomic>
#include <chrono>
#include <format>
#include <span>
#include <vector>

#include "Config.h"
#include "areas/items/StatsReader.h"
#include "core/common/CommonUtils.h"
#include "core/common/Texts.h"
#include "core/game/BodyParts.h"
#include "core/game/DamageKinds.h"
#include "core/game/Forms.h"
#include "core/game/GameText.h"
#include "core/game/Hits.h"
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
    using cheats_tools::areas::developer::debugviews::DAMAGE_TAKEN;

    // the height of a billboard label's capitals per unit of distance at size 1, as the framework's overlay lays it out
    constexpr float LABEL_HEIGHT_PER_DISTANCE = 0.0056f;

    // set on the game thread: the readout (the hits the player deals) and the hits the player takes
    std::atomic_bool g_on = false;
    std::atomic_bool g_takenOn = false;
    HitLog g_log;

    // the readout's subscription to the framework's hits
    constexpr auto HITS_KEY = "HitReadout";

    double nowSeconds()
    {
        return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    std::string nameOf(const RE::ObjectRefHandle& handle)
    {
        const auto ref = handle.get();
        const auto name = ref ? ref->GetDisplayFullName() : nullptr;
        return name ? f4cf::game::gameTextToUtf8(name) : std::string();
    }

    /**
     * Where a hit landed as the readout says it: its limb, or for a part that is none of a human's limbs (a tail, a
     * combat inhibitor) the part's name as VATS shows it; empty for none.
     */
    std::string limbText(const Hit& hit)
    {
        if (hit.limb.empty()) {
            return {};
        }
        return hit.limb == OTHER_LIMB ? hit.partName : common::text(std::format("debug.limb.{}", hit.limb));
    }

    /**
     * What a hit's label says under its damage: the limb, a critical, a sneak attack and a kill.
     */
    std::string tagsText(const Hit& hit, const bool withLimb)
    {
        std::vector<std::string> tags;
        if (withLimb) {
            if (auto limb = limbText(hit); !limb.empty()) {
                tags.push_back(std::move(limb));
            }
        }
        if (hit.critical) {
            tags.push_back(common::text("debug.hit.crit"));
        }
        if (hit.sneak) {
            tags.push_back(common::text("debug.hit.sneak"));
        }
        if (hit.killed) {
            tags.push_back(common::text("debug.hit.killed"));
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

    /**
     * The health a hit took as Last hits and its label say it: what its target lost by it, once that came (a killing
     * hit's what was left), else its damage to health.
     */
    float healthOf(const Hit& hit)
    {
        return hit.lost.value_or(hit.health);
    }

#ifdef ENABLE_FALLOUT_VR
    /**
     * Shows a label at a place, for the config's seconds at its size: a damage, and under it the tags where there are
     * any. The second line is set below by the first's height at the distance it is seen from, as the overlay keeps a
     * label's apparent size.
     */
    void showLabelAt(const Hit& hit, const std::string& damage, const std::string& tags, const debug::Color color)
    {
        const RE::NiPoint3 at(hit.x, hit.y, hit.z);
        auto& dd = debug::dd();
        // under the panel, which stays readable over a hit behind it
        const auto layer = dd.layerScope(debug::Layer::UnderPanels);
        const float size = cheats_tools::g_config.damageSize;
        const float seconds = cheats_tools::g_config.damageSeconds;
        dd.label(damage, at, color, size, seconds);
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

    /**
     * Shows a hit the player dealt where it landed: the health it took ("96 · 8 hits"), in amber for a critical, and
     * under it the limb and tags.
     */
    void showLabel(const Hit& hit)
    {
        const auto color = hit.critical ? debug::Color::rgba(255, 191, 51) : debug::colors::White;
        const auto damage = hit.count > 1 ? common::formatText("debug.hit.labelMerged", damageNumber(healthOf(hit)), hit.count) : damageNumber(healthOf(hit));
        showLabelAt(hit, damage, tagsText(hit, true), color);
    }

    /**
     * Shows what an effect the player dealt (fire, poison, bleeding) took since its label last showed, where the target
     * stands, in orange, "over time" under it.
     */
    void showEffectLabel(const Hit& hit)
    {
        auto tags = common::text("debug.loss.label");
        if (hit.killed) {
            tags += " · " + common::text("debug.hit.killed");
        }
        showLabelAt(hit, damageNumber(hit.unlabeled), tags, debug::Color::rgba(255, 140, 64));
    }
#endif

    /**
     * A hit the framework copied, as Last hits keeps it: its damage to health times the difficulty's multiplier, and its
     * total, resisted, physical and typed times that and the body part's (the framework's getBodyPartDamageMult: a
     * human's head ×2), which the hit data's health has in it and its total not, so they add up as the target takes them; physical and typed before resistance,
     * as the total is, the typed by kind (the weapon given, so the Cryolator's is cryo); the names and the limb read now, on the game
     * thread, the limb by the target's race, as a dog's right legs are in a human's right arm's places; the position
     * where it struck, or for an explosion's, which strikes at no point, above where the target stood.
     */
    Hit toLogHit(const f4cf::game::Hit& hit)
    {
        using Flag = RE::HitData::Flag;
        const auto target = hit.target.get();
        const auto actor = target ? target->As<RE::Actor>() : nullptr;
        const float partMult = actor ? f4cf::game::getBodyPartDamageMult(*actor, hit.damageLimb) : 1.0f;
        // the damage the target takes, as the difficulty and the body part multiply the hit data's
        const float times = hit.difficultyMult * partMult;
        const auto at = hit.impact.value_or(hit.targetPosition + RE::NiPoint3(0.0f, 0.0f, 60.0f));
        const auto weapon = hit.weapon;
        Hit logHit{ .attacker = hit.attackerId,
            .target = hit.targetId,
            .attackerName = nameOf(hit.attacker),
            .targetName = nameOf(hit.target),
            .dealt = hit.byPlayer,
            .taken = hit.onPlayer,
            .hasData = hit.usesHitData,
            .health = hit.healthDamage * hit.difficultyMult,
            .total = hit.totalDamage * times,
            .resisted = (hit.resistedPhysicalDamage + hit.resistedTypedDamage) * times,
            .blocked = hit.percentBlocked,
            .physical = (hit.physicalDamage + hit.resistedPhysicalDamage) * times,
            .limbDamage = hit.targetedLimbDamage,
            .criticalMult = hit.criticalDamageMult,
            .sneakMult = hit.sneakAttackBonus,
            .difficultyMult = hit.difficultyMult,
            .partMult = partMult,
            .weapon = weapon ? weapon->formID : 0,
            // without an item-sorting mod's tag ("[Grenade] Molotov Cocktail"), as the item lists show names
            .weaponName = weapon ? std::string(cheats_tools::items::withoutTag(f4cf::game::getFormName(*weapon))) : std::string(),
            .bodyPart = static_cast<int>(hit.damageLimb),
            .critical = hit.flags.all(Flag::kCritical),
            .sneak = hit.flags.all(Flag::kSneakAttack),
            .x = at.x,
            .y = at.y,
            .z = at.z,
            .time = std::chrono::duration<double>(hit.time.time_since_epoch()).count(),
            .hitIds = { hit.id } };
        for (const auto& [type, value] : hit.damageTypes) {
            if (!type) {
                continue;
            }
            auto kind = cheats_tools::areas::items::damageKindOf(*type, weapon);
            if (kind == f4cf::game::damageKindId(f4cf::game::DamageKind::Physical)) {
                logHit.physical += value * times;
            } else {
                addAmount(logHit.typed, std::move(kind), value * times);
            }
        }
        if (actor) {
            if (const auto limb = f4cf::game::getLimb(*actor, hit.damageLimb)) {
                logHit.limb = f4cf::game::limbId(*limb);
                logHit.partName = f4cf::game::getBodyPartName(*actor, hit.damageLimb);
            }
        }
        return logHit;
    }

    /**
     * The framework's hits since the last frame, those the player dealt or took: each on an actor goes into Last hits, a
     * hit the player dealt while the readout is on and one the player took while Hits you take is; a hit on what is not
     * an actor (a car, a sign) is left out.
     */
    void takeHits(const std::span<const f4cf::game::Hit> hits)
    {
        for (const auto& hit : hits) {
            if (hit.targetIsActor && ((hit.byPlayer && g_on) || (hit.onPlayer && g_takenOn))) {
                g_log.add(toLogHit(hit));
            }
        }
    }

    /**
     * The framework's health losses since the last frame, those of the player's hits and effects while the readout is on
     * and those on the player while Hits you take is: each to its hit's entry, or with no hit to an effect's; the names
     * and where the target stands read now, on the game thread.
     */
    void takeLosses(const std::span<const f4cf::game::HealthLoss> losses)
    {
        for (const auto& loss : losses) {
            if (!((loss.byPlayer && g_on) || (loss.onPlayer && g_takenOn))) {
                continue;
            }
            const auto target = loss.target.get();
            const auto at = target ? RE::NiPoint3(target->data.location.x, target->data.location.y, target->data.location.z + 60.0f) : RE::NiPoint3();
            g_log.addLoss({ .attacker = loss.attackerId,
                .target = loss.targetId,
                .attackerName = nameOf(loss.attacker),
                .targetName = nameOf(loss.target),
                .dealt = loss.byPlayer,
                .taken = loss.onPlayer,
                .hitId = loss.hitId,
                .amount = loss.amount,
                .healthAfter = loss.healthAfter,
                .time = std::chrono::duration<double>(loss.time.time_since_epoch()).count(),
                .x = at.x,
                .y = at.y,
                .z = at.z });
        }
    }

    /**
     * Shows each hit the player dealt once no more pellets can join it, and each second what the player's effects took
     * since their labels last showed.
     */
    void showLabels()
    {
        const double now = nowSeconds();
        for (auto& hit : g_log.hits()) {
            if (hit.effect) {
                if (effectLabelDue(hit, now)) {
#ifdef ENABLE_FALLOUT_VR
                    if (hit.dealt) {
                        showEffectLabel(hit);
                    }
#endif
                    hit.unlabeled = 0.0f;
                    hit.labelTime = now;
                }
                continue;
            }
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
     * Turns the readout (DAMAGE) or Hits you take (DAMAGE_TAKEN) on or off. While either is on the readout takes the
     * framework's hits and health losses, which the game's reach only once a mod asks for them; with both off it takes
     * none and those waiting for it are dropped.
     */
    void turn(const std::string_view id, const bool on)
    {
        const bool wasTaking = g_on || g_takenOn;
        (id == DAMAGE ? g_on : g_takenOn) = on;
        const bool taking = g_on || g_takenOn;
        if (wasTaking && !taking) {
            f4cf::game::unsubscribeFromHits(HITS_KEY);
            f4cf::game::unsubscribeFromHealthLoss(HITS_KEY);
        } else if (!wasTaking && taking) {
            if (!f4cf::game::subscribeToHits(HITS_KEY, f4cf::game::HitFilter::Player, takeHits)) {
                logger::warn("Debug views: {} takes no hits, the game's hits could not be watched", id);
            }
            if (!f4cf::game::subscribeToHealthLoss(HITS_KEY, f4cf::game::HitFilter::Player, takeLosses)) {
                logger::warn("Debug views: {} takes no health loss, the game's could not be watched", id);
            }
        }
        logger::info("Debug views: {} {}", id, on ? "on" : "off");
    }

    ActionResult switched(const std::string_view id, const bool on)
    {
        auto result = ActionResult::done(common::formatText(on ? "debug.on" : "debug.off", common::text(std::string("action.") + std::string(id))));
        result.data = { { "on", on } };
        return result;
    }

    /**
     * One of the readout's switches, its state in `flag`: a temporary action turned on and off by its `on` parameter,
     * refused with no game loaded.
     */
    Action readoutSwitch(const char* id, const std::atomic_bool& flag)
    {
        return { .id = id,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [id](const Params& params) {
                    const bool on = params.getBool("on");
                    if (on && !RE::PlayerCharacter::GetSingleton()) {
                        return ActionResult::refused(common::text("player.noGame"));
                    }
                    turn(id, on);
                    return switched(id, on);
                },
            .isOn =
                [&flag] {
                    return flag.load();
                },
            .turnOff =
                [id] {
                    turn(id, false);
                    return switched(id, false);
                } };
    }
}

namespace cheats_tools::areas::developer::debugviews
{
    /**
     * Registers the readout's switches: the damage readout, on which each hit the player deals goes under Last hits and
     * in VR shows its damage where it lands; and Hits you take, on which each hit the player takes goes under Last hits
     * too. Apart, so a fight's hits on the player do not fill the list while the player's are what is looked at.
     */
    void registerHitReadout(ActionRegistry& registry)
    {
        registry.add(readoutSwitch(DAMAGE, g_on));
        registry.add(readoutSwitch(DAMAGE_TAKEN, g_takenOn));
    }

    /**
     * Each frame while the readout is on: the labels of the hits no more pellets can join shown.
     */
    void onHitReadoutFrameUpdate()
    {
        if (g_on) {
            showLabels();
        }
    }

    /**
     * On a new game and each save load: the readout and Hits you take off and Last hits empty, a checkpoint the panel
     * loaded too, which turns them on again. A switch that is off is left alone, so a load logs nothing for it.
     */
    void onHitReadoutSessionLoaded()
    {
        for (const auto& [id, flag] : { std::pair{ DAMAGE, &g_on }, std::pair{ DAMAGE_TAKEN, &g_takenOn } }) {
            if (*flag) {
                turn(id, false);
            }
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
        const auto limb = limbText(hit);
        return limb.empty() ? who : common::formatText("debug.hit.where", who, limb);
    }

    /**
     * A hit's damage as Last hits says it: "34 of 41 · 7 resisted · 25% blocked · crit", the health it took (a killing
     * hit's what was left, "killed") of the total, with "8 hits" for a shot's pellets; "no hit data" for a hit that
     * carries none; for an effect what it took and over how long, "12 over 4 s".
     */
    std::string hitDamage(const Hit& hit)
    {
        if (hit.effect) {
            const auto seconds = static_cast<int>((std::max)(1L, std::lround(hit.lastTime - hit.time)));
            auto text = common::formatText("debug.loss.overTime", damageNumber(hit.health), seconds);
            return hit.killed ? text + " · " + common::text("debug.hit.killed") : text;
        }
        if (!hit.hasData) {
            return common::text("debug.hit.noData");
        }
        std::string text = common::formatText("debug.hit.ofTotal", damageNumber(healthOf(hit)), damageNumber(hit.total));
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
     * instance), the physical part of the damage and the rest by kind, before resistance as the total ("14 energy";
     * "typed" for what the total has past the kinds the hit data names; a kind's name alone where it has no amount, as
     * under god mode), the damage to the limb, and a critical's
     * and a sneak attack's multipliers, the body part's (named by its limb, else "part") and the difficulty's where they are not 1 ("Laser Musket · 4 physical, 12 energy ·
     * limb 9 · crit ×2 · head ×2 · difficulty ×0.5"); empty for a hit with no hit data; for an effect, who dealt it to the
     * player and that it came with no hit.
     */
    std::string hitDetail(const Hit& hit)
    {
        if (hit.effect) {
            const auto from = hit.taken && !hit.attackerName.empty() ? common::formatText("debug.loss.from", hit.attackerName) + " · " : std::string();
            return from + common::text("debug.loss.detail");
        }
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
        float rest = hit.total - hit.physical;
        for (const auto& [kind, amount] : hit.typed) {
            const auto key = "damageType." + kind;
            const auto name = common::Texts::get().has(key) ? common::text(key) : kind;
            damage.push_back(amount >= 0.5f ? common::formatText("debug.hit.typed", damageNumber(amount), name) : name);
            rest -= amount;
        }
        if (rest >= 0.5f) {
            damage.push_back(common::formatText("debug.hit.typed", damageNumber(rest), common::text("debug.hit.typedNone")));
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
        if (!common::fEqual(hit.partMult, 1.0f)) {
            // a part of no limb has no name to say (its name is the editor's), so it is "part"
            const auto where = limbText(hit);
            parts.push_back(common::formatText("debug.hit.partMult", where.empty() ? common::text("debug.hit.part") : where, multiplier(hit.partMult)));
        }
        if (!common::fEqual(hit.difficultyMult, 1.0f)) {
            parts.push_back(common::formatText("debug.hit.difficultyMult", multiplier(hit.difficultyMult)));
        }
        std::string text;
        for (const auto& part : parts) {
            text += text.empty() ? part : " · " + part;
        }
        return text;
    }

    namespace
    {
        /**
         * A hit's typed damage by kind, for devbench.
         */
        json typedJson(const std::vector<KindAmount>& typed)
        {
            json list = json::array();
            for (const auto& [kind, amount] : typed) {
                list.push_back({ { "kind", kind }, { "amount", amount } });
            }
            return list;
        }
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
                { "typed", typedJson(hit.typed) },
                { "limbDamage", hit.limbDamage },
                { "criticalMult", hit.criticalMult },
                { "sneakMult", hit.sneakMult },
                { "difficultyMult", hit.difficultyMult },
                { "partMult", hit.partMult },
                { "weapon", std::format("{:08X}", hit.weapon) },
                { "weaponName", hit.weaponName },
                { "detail", hitDetail(hit) },
                { "bodyPart", hit.bodyPart },
                { "limb", hit.limb },
                { "partName", hit.partName },
                { "critical", hit.critical },
                { "sneak", hit.sneak },
                { "count", hit.count },
                { "position", json::array({ hit.x, hit.y, hit.z }) },
                { "labelShown", hit.labelShown },
                { "lost", hit.lost ? json(*hit.lost) : json(nullptr) },
                { "killed", hit.killed },
                { "effect", hit.effect },
                { "seconds", hit.effect ? hit.lastTime - hit.time : 0.0 } });
        }
        return { { "on", g_on.load() }, { "takenOn", g_takenOn.load() }, { "hits", hits } };
    }
}
