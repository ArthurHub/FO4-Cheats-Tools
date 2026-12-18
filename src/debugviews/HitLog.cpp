#include "HitLog.h"

#include <algorithm>

namespace cheats_tools::debugviews
{
    /**
     * Adds a hit: to the newest hit entry (an effect entry passed over) where it is the same attacker's on the same target
     * within MERGE_SECONDS of the entry's first hit (the damage summed, the flags kept, the body part kept only where every
     * hit has the same), else as a new entry, the oldest dropped past HITS_KEPT.
     */
    void HitLog::add(Hit hit)
    {
        if (const auto found = std::ranges::find(_hits, false, &Hit::effect); found != _hits.end()) {
            auto& newest = *found;
            if (newest.attacker == hit.attacker && newest.target == hit.target && hit.time - newest.time <= MERGE_SECONDS && !newest.labelShown) {
                newest.health += hit.health;
                newest.total += hit.total;
                newest.resisted += hit.resisted;
                newest.physical += hit.physical;
                newest.limbDamage += hit.limbDamage;
                newest.criticalMult = (std::max)(newest.criticalMult, hit.criticalMult);
                newest.sneakMult = (std::max)(newest.sneakMult, hit.sneakMult);
                newest.blocked = (newest.blocked * static_cast<float>(newest.count) + hit.blocked) / static_cast<float>(newest.count + 1);
                newest.critical = newest.critical || hit.critical;
                newest.sneak = newest.sneak || hit.sneak;
                newest.hasData = newest.hasData && hit.hasData;
                for (auto& [kind, amount] : hit.typed) {
                    addAmount(newest.typed, std::move(kind), amount);
                }
                if (newest.weapon != hit.weapon) {
                    newest.weapon = 0;
                    newest.weaponName.clear();
                }
                if (newest.bodyPart != hit.bodyPart || newest.limb != hit.limb) {
                    newest.bodyPart = NO_BODY_PART;
                    newest.partMult = 1.0f;
                    newest.limb.clear();
                    newest.partName.clear();
                }
                newest.hitIds.insert(newest.hitIds.end(), hit.hitIds.begin(), hit.hitIds.end());
                ++newest.count;
                return;
            }
        }
        _hits.push_front(std::move(hit));
        while (_hits.size() > HITS_KEPT) {
            _hits.pop_back();
        }
    }

    /**
     * Adds health an actor lost. A loss from a hit goes to the entry with that hit, which then says what its target lost;
     * one whose hit is not listed is left out. A loss with no hit goes to the effect entry of its attacker on its target
     * while that entry lost some within EFFECT_GAP_SECONDS, which moves to the top as it grows, else it starts one.
     */
    void HitLog::addLoss(const Loss& loss)
    {
        if (loss.hitId != 0) {
            for (auto& hit : _hits) {
                if (std::ranges::find(hit.hitIds, loss.hitId) != hit.hitIds.end()) {
                    hit.lost = hit.lost.value_or(0.0f) + loss.amount;
                    hit.killed = hit.killed || loss.healthAfter <= 0.0f;
                    return;
                }
            }
            return;
        }
        Hit entry{ .attacker = loss.attacker,
            .target = loss.target,
            .attackerName = loss.attackerName,
            .targetName = loss.targetName,
            .dealt = loss.dealt,
            .taken = loss.taken,
            .hasData = false,
            .time = loss.time,
            .effect = true,
            .labelTime = loss.time };
        const auto found = std::ranges::find_if(_hits, [&loss](const Hit& hit) {
            return hit.effect && hit.attacker == loss.attacker && hit.target == loss.target && loss.time - hit.lastTime <= EFFECT_GAP_SECONDS;
        });
        if (found != _hits.end()) {
            entry = std::move(*found);
            _hits.erase(found);
        }
        entry.health += loss.amount;
        entry.unlabeled += loss.amount;
        entry.lastTime = loss.time;
        entry.killed = entry.killed || loss.healthAfter <= 0.0f;
        entry.x = loss.x;
        entry.y = loss.y;
        entry.z = loss.z;
        _hits.push_front(std::move(entry));
        while (_hits.size() > HITS_KEPT) {
            _hits.pop_back();
        }
    }

    void HitLog::clear()
    {
        _hits.clear();
    }

    const std::deque<Hit>& HitLog::hits() const
    {
        return _hits;
    }

    std::deque<Hit>& HitLog::hits()
    {
        return _hits;
    }

    /**
     * Adds an amount of a kind: to the kind's entry where there is one, else as a new entry after the others.
     */
    void addAmount(std::vector<KindAmount>& amounts, std::string kind, const float amount)
    {
        const auto found = std::ranges::find(amounts, kind, &KindAmount::kind);
        if (found != amounts.end()) {
            found->amount += amount;
        } else {
            amounts.push_back({ .kind = std::move(kind), .amount = amount });
        }
    }

    /**
     * A damage type's id where it is of no kind, as its text's key ends (`damageType.energy`): its editor ID without the "dt" the game's
     * own start with, its first letter lower case ("dtRadiationExposure" is "radiationExposure").
     */
    std::string damageTypeId(const std::string_view editorId)
    {
        std::string id(editorId.starts_with("dt") && editorId.size() > 2 ? editorId.substr(2) : editorId);
        if (!id.empty() && id.front() >= 'A' && id.front() <= 'Z') {
            id.front() = static_cast<char>(id.front() - 'A' + 'a');
        }
        return id;
    }

    /**
     * Whether an effect entry's label shows now: it has lost at least half a point since its label last showed, and
     * EFFECT_LABEL_SECONDS have passed since then.
     */
    bool effectLabelDue(const Hit& hit, const double now)
    {
        return hit.effect && hit.unlabeled >= 0.5f && now - hit.labelTime >= EFFECT_LABEL_SECONDS;
    }

    /**
     * Whether no more hits can join the entry: MERGE_SECONDS have passed since its first.
     */
    bool mergeWindowClosed(const Hit& hit, const double now)
    {
        return now - hit.time > MERGE_SECONDS;
    }
}
