#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::debugviews
{
    // how many hits Last hits keeps, and how close in time hits of one attacker on one target are one
    inline constexpr std::size_t HITS_KEPT = 20;
    inline constexpr double MERGE_SECONDS = 0.1;

    // the body part type the hit data has for no limb
    inline constexpr int NO_LIMB = -1;

    /**
     * A hit the player dealt or took, as the hit data has it; several within MERGE_SECONDS of the first are one, their
     * damage summed and counted (a shotgun's pellets). `health`, `total`, `resisted` and `physical` have the
     * difficulty in them, `difficultyMult` what it multiplied the hit data's damage by (1 for none).
     * `blocked` is the share of the damage a block took, 0 to 1;
     * `physical` the part of `total` that is physical, the rest typed, of the `damageTypes` the hit data names by their
     * editor IDs (dtEnergy, dtRadiationExposure); `limbDamage` the damage
     * to the limb hit; `criticalMult` and `sneakMult` the multipliers a critical and a sneak attack applied (1 for none).
     */
    struct Hit
    {
        std::uint32_t attacker = 0;
        std::uint32_t target = 0;
        std::string attackerName;
        std::string targetName;
        bool dealt = false;
        bool taken = false;
        bool hasData = true;
        float health = 0.0f;
        float total = 0.0f;
        float resisted = 0.0f;
        float blocked = 0.0f;
        float physical = 0.0f;
        float limbDamage = 0.0f;
        float criticalMult = 1.0f;
        float sneakMult = 1.0f;
        float difficultyMult = 1.0f;
        std::uint32_t weapon = 0;
        std::string weaponName;
        std::vector<std::string> damageTypes;
        int limb = NO_LIMB;
        bool critical = false;
        bool sneak = false;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        double time = 0.0;
        int count = 1;
        bool labelShown = false;
    };

    /**
     * The hits of the session, the newest first, at most HITS_KEPT: a hit of the newest entry's attacker on its target
     * within MERGE_SECONDS of that entry's first hit is added to it, else it starts an entry of its own.
     */
    class HitLog
    {
    public:
        void add(Hit hit);
        void clear();
        [[nodiscard]] const std::deque<Hit>& hits() const;
        std::deque<Hit>& hits();

    private:
        std::deque<Hit> _hits;
    };

    std::string_view limbId(int limb);
    std::string damageTypeId(std::string_view editorId);
    bool mergeWindowClosed(const Hit& hit, double now);
}
