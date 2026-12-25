#include "ClearArea.h"

#include <algorithm>
#include <map>

namespace cheats_tools::world
{
    /**
     * The word its action's id and its texts have it by.
     */
    std::string_view clearAreaId(const ClearArea what)
    {
        switch (what) {
        case ClearArea::Kill:
            return "kill";
        case ClearArea::Pacify:
            return "pacify";
        default:
            return "resurrect";
        }
    }

    /**
     * An actor the action would change nothing of is not in it at all; a companion and one a quest needs are left out.
     */
    Taken takes(const ClearArea what, const ActorFacts& actor)
    {
        if (actor.dead != (what == ClearArea::Resurrect)) {
            return Taken::Nothing;
        }
        if ((what == ClearArea::Resurrect && actor.placedDead) || (what == ClearArea::Pacify && actor.pacified)) {
            return Taken::Nothing;
        }
        return actor.companion || actor.questCritical ? Taken::LeftOut : Taken::Yes;
    }

    /**
     * How many have each name, the most first, then by name.
     */
    std::vector<NameCount> countNames(const std::vector<std::string>& names)
    {
        std::map<std::string, std::size_t> counts;
        for (const auto& name : names) {
            ++counts[name];
        }
        std::vector<NameCount> sorted;
        sorted.reserve(counts.size());
        for (const auto& [name, count] : counts) {
            sorted.push_back({ .name = name, .count = count });
        }
        std::ranges::stable_sort(sorted, std::ranges::greater{}, &NameCount::count);
        return sorted;
    }
}
