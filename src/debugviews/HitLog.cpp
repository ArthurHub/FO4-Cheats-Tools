#include "HitLog.h"

#include <algorithm>

namespace cheats_tools::debugviews
{
    /**
     * Adds a hit: to the newest entry where it is the same attacker's on the same target within MERGE_SECONDS of the
     * entry's first hit (the damage summed, the flags kept, the body part kept only where every hit has the same), else as
     * a new entry, the oldest dropped past HITS_KEPT.
     */
    void HitLog::add(Hit hit)
    {
        if (!_hits.empty()) {
            auto& newest = _hits.front();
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
                for (auto& type : hit.damageTypes) {
                    if (std::ranges::find(newest.damageTypes, type) == newest.damageTypes.end()) {
                        newest.damageTypes.push_back(std::move(type));
                    }
                }
                if (newest.weapon != hit.weapon) {
                    newest.weapon = 0;
                    newest.weaponName.clear();
                }
                if (newest.bodyPart != hit.bodyPart || newest.limb != hit.limb) {
                    newest.bodyPart = NO_BODY_PART;
                    newest.limb.clear();
                    newest.partName.clear();
                }
                ++newest.count;
                return;
            }
        }
        _hits.push_front(std::move(hit));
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
     * A damage type's id, as its text's key ends (`damageType.energy`): its editor ID without the "dt" the game's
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
     * Whether no more hits can join the entry: MERGE_SECONDS have passed since its first.
     */
    bool mergeWindowClosed(const Hit& hit, const double now)
    {
        return now - hit.time > MERGE_SECONDS;
    }
}
