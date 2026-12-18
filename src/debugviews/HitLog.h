#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::debugviews
{
    // how many hits Last hits keeps, and how close in time hits of one attacker on one target are one
    inline constexpr std::size_t HITS_KEPT = 20;
    inline constexpr double MERGE_SECONDS = 0.1;

    // how long health lost with no hit (fire, poison, bleeding) may stop and still be one effect's, and how often the
    // label where it burns shows what it took since the last
    inline constexpr double EFFECT_GAP_SECONDS = 1.0;
    inline constexpr double EFFECT_LABEL_SECONDS = 1.0;

    // the body part the hit data has for none, as an explosion's
    inline constexpr int NO_BODY_PART = -1;

    // the limb of a body part that is none of a human's, as a tail or a robot's combat inhibitor
    inline constexpr std::string_view OTHER_LIMB = "other";

    /**
     * Damage of one kind, by the kind's id ("energy", "cryo": the framework's damageKindId, else a type's own id where it
     * is of no kind), and its amount.
     */
    struct KindAmount
    {
        std::string kind;
        float amount = 0.0f;
    };

    /**
     * A hit the player dealt or took, as the hit data has it; several within MERGE_SECONDS of the first are one, their
     * damage summed and counted (a shotgun's pellets). `health`, `total`, `resisted`, `physical` and `typed` have the
     * difficulty and the body part's multiplier in them: `difficultyMult` and `partMult` (the race's for the part hit, a
     * human's head ×2) are what they multiplied the hit data's damage by (1 for none).
     * `blocked` is the share of the damage a block took, 0 to 1;
     * `physical` the part of `total` that is physical and `typed` the rest by kind, both before resistance as `total` is;
     * `limbDamage` the damage to the limb hit; `criticalMult` and `sneakMult` the multipliers a critical and a sneak attack applied (1 for none).
     * `bodyPart` is the place in the target's race's body part data the hit names, `limb` the limb that part is of
     * ("head", "leftArm", OTHER_LIMB; empty for none) and `partName` the part's name as VATS shows it.
     *
     * `hitIds` are the framework's ids of the hits in it, by which the health their target lost finds them: `lost` is
     * that health, as the game took it (a killing hit's what the target had left), none before it comes, and `killed`
     * whether the target's health ended at 0 or below.
     *
     * An `effect` entry is health lost with no hit (fire, poison, bleeding): `health` the sum, from `time` to `lastTime`,
     * at the target's place when it last lost some; `unlabeled` what it lost since its label last showed, at `labelTime`.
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
        float partMult = 1.0f;
        std::uint32_t weapon = 0;
        std::string weaponName;
        std::vector<KindAmount> typed;
        int bodyPart = NO_BODY_PART;
        std::string limb;
        std::string partName;
        bool critical = false;
        bool sneak = false;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        double time = 0.0;
        int count = 1;
        bool labelShown = false;
        std::vector<std::uint64_t> hitIds;
        std::optional<float> lost;
        bool killed = false;
        bool effect = false;
        double lastTime = 0.0;
        float unlabeled = 0.0f;
        double labelTime = 0.0;
    };

    /**
     * Health an actor lost, as the readout takes it from the framework: who lost it and who dealt it, the hit it comes
     * from (0 for none: an effect), how much, the health after, when, and where the target stood.
     */
    struct Loss
    {
        std::uint32_t attacker = 0;
        std::uint32_t target = 0;
        std::string attackerName;
        std::string targetName;
        bool dealt = false;
        bool taken = false;
        std::uint64_t hitId = 0;
        float amount = 0.0f;
        float healthAfter = 0.0f;
        double time = 0.0;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    /**
     * The hits of the session, the newest first, at most HITS_KEPT: a hit of the newest hit entry's attacker on its
     * target within MERGE_SECONDS of that entry's first hit is added to it, else it starts an entry of its own. The
     * health lost with no hit is gathered into effect entries beside them.
     */
    class HitLog
    {
    public:
        void add(Hit hit);
        void addLoss(const Loss& loss);
        void clear();
        [[nodiscard]] const std::deque<Hit>& hits() const;
        std::deque<Hit>& hits();

    private:
        std::deque<Hit> _hits;
    };

    void addAmount(std::vector<KindAmount>& amounts, std::string kind, float amount);
    std::string damageTypeId(std::string_view editorId);
    bool mergeWindowClosed(const Hit& hit, double now);
    bool effectLabelDue(const Hit& hit, double now);
}
