#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "core/game/Conditions.h"

namespace cheats_tools::areas::conditions
{
    /**
     * What carries the conditions: the AI package an actor runs, an effect active on one, a perk's rank, a quest, or an idle.
     */
    enum class OwnerKind : std::uint8_t
    {
        Package,
        Effect,
        Perk,
        Quest,
        Idle,
    };

    /**
     * A form whose conditions are shown: a package's, a perk's first rank's, a quest's or an idle's form ID; an active effect's is
     * its magic effect's, with the number the game gives it on the actor, the spell it comes from and its place there, as a
     * magic effect may be active more than once, and has no number until it first acts; any source where none is named.
     * A package, an effect and an idle are an actor's, the player's where none is named.
     */
    struct Owner
    {
        OwnerKind kind = OwnerKind::Package;
        std::uint32_t formId = 0;
        std::uint16_t effect = 0;
        std::uint32_t source = 0;
        std::uint32_t place = 0;
        std::uint32_t actor = 0;

        auto operator<=>(const Owner&) const = default;
    };

    // opens the page of an owner's conditions under the page shown, by the name its crumb has
    using OpenConditions = std::function<void(const Owner& owner, const std::string& name)>;

    /**
     * An owner as a list shows it: its name, and what tells it apart (an effect's spell).
     */
    struct NamedOwner
    {
        Owner owner;
        std::string name;
        std::string detail;
    };

    /**
     * One list of conditions of an owner, evaluated: which it is by its text's id, with the rank or the node's name its
     * title has; and a perk's rank's level, which the game asks beside the conditions.
     */
    struct ConditionGroup
    {
        std::string id;
        std::string part;
        f4cf::game::CheckedConditions conditions;
        // the level the rank needs, 0 for none, and whether the player has it
        int level = 0;
        bool levelReached = true;

        [[nodiscard]] f4cf::game::ConditionResult result() const
        {
            return levelReached ? conditions.result : f4cf::game::ConditionResult::False;
        }
    };

    /**
     * An owner's conditions as they are now: its name, plugin and form ID, its lists, those with no condition left out,
     * and whether what it needs next holds: a package's list, both of an effect's, a perk's next rank's; a quest's lists
     * are asked at different times, so it has none.
     */
    struct OwnerConditions
    {
        std::string name;
        std::string plugin;
        std::uint32_t formId = 0;
        std::vector<ConditionGroup> groups;
        std::optional<f4cf::game::ConditionResult> result;
    };

    std::vector<NamedOwner> packageAndEffects(RE::Actor& actor);
    std::optional<OwnerConditions> readOwnerConditions(const Owner& owner);
    bool questHasConditions(std::uint32_t formId);
    nlohmann::json readConditionsQuery(const nlohmann::json& args);
}
