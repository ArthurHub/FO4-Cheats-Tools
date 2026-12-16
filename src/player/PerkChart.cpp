#include "PerkChart.h"

#include <algorithm>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

namespace cheats_tools::player
{
    namespace
    {
        // the longest chain of ranks followed, so a chain that loops ends
        constexpr std::size_t MAX_RANKS = 100;
    }

    /**
     * The chart of the load order's perks: each first rank that is playable, not hidden and named, with the ranks its
     * chain of next ranks gives. A first rank is no record's next rank, or, in a chain that loops back to its start as
     * the game's own perks do, the rank of the loop with the lowest level. A perk is under the SPECIAL its first rank
     * requires, else under Other. Under a SPECIAL perks go by the value they need and then by name, as the game's chart
     * has them; under Other by plugin in load order and then by name.
     */
    PerkChart::PerkChart(const std::vector<PerkRecord>& records)
    {
        std::unordered_map<std::uint32_t, const PerkRecord*> byForm;
        std::unordered_set<std::uint32_t> isNext;
        for (const auto& record : records) {
            byForm.emplace(record.formId, &record);
            if (record.next) {
                isNext.insert(*record.next);
            }
        }
        const auto nextOf = [&](const PerkRecord& rank) -> const PerkRecord* {
            const auto next = rank.next ? byForm.find(*rank.next) : byForm.end();
            return next == byForm.end() ? nullptr : next->second;
        };

        // the first ranks: those no record names, then one of each loop no such chain reaches
        std::vector<const PerkRecord*> starts;
        std::unordered_set<std::uint32_t> reached;
        for (const auto& record : records) {
            if (!isNext.contains(record.formId)) {
                starts.push_back(&record);
                for (auto rank = &record; rank && reached.insert(rank->formId).second;) {
                    rank = nextOf(*rank);
                }
            }
        }
        for (const auto& record : records) {
            if (reached.contains(record.formId)) {
                continue;
            }
            std::vector<const PerkRecord*> walk;
            std::unordered_set<std::uint32_t> walked;
            for (auto rank = &record; rank && !reached.contains(rank->formId) && walked.insert(rank->formId).second;) {
                walk.push_back(rank);
                rank = nextOf(*rank);
            }
            const auto lowest = std::ranges::min_element(walk, {}, [](const PerkRecord* rank) {
                return std::pair{ rank->level, rank->formId };
            });
            if (lowest != walk.end() && nextOf(*walk.back()) && walked.contains(nextOf(*walk.back())->formId)) {
                starts.push_back(*lowest);
            }
            for (const auto rank : walk) {
                reached.insert(rank->formId);
            }
        }

        std::vector<std::tuple<std::size_t, std::size_t, int, std::string, std::uint32_t, std::size_t>> order;
        for (const auto start : starts) {
            const auto& record = *start;
            if (!record.playable || record.hidden || record.name.empty()) {
                continue;
            }
            Perk perk{ .name = record.name,
                .plugin = record.plugin,
                .localId = record.localId,
                .section = record.special && *record.special < SPECIAL_COUNT ? *record.special : OTHER_SECTION,
                .specialValue = record.special ? record.specialValue : 0,
                .folded = search::FoldedName(record.name) };
            std::unordered_set<std::uint32_t> seen;
            for (auto rank = &record; rank && perk.ranks.size() < MAX_RANKS && seen.insert(rank->formId).second;) {
                perk.ranks.push_back(rank->formId);
                perk.levels.push_back(rank->level);
                rank = nextOf(*rank);
            }
            const bool other = perk.section == OTHER_SECTION;
            order.emplace_back(perk.section, other ? record.pluginRank : 0, other ? 0 : perk.specialValue, perk.name, record.formId, _perks.size());
            _perks.push_back(std::move(perk));
        }

        std::ranges::sort(order);
        std::vector<Perk> sorted;
        sorted.reserve(_perks.size());
        for (const auto& entry : order) {
            sorted.push_back(std::move(_perks[std::get<5>(entry)]));
        }
        _perks = std::move(sorted);
    }

    /**
     * The places of a section's perks, in the chart's order.
     */
    std::vector<std::size_t> PerkChart::section(const std::size_t section) const
    {
        std::vector<std::size_t> places;
        for (std::size_t place = 0; place < _perks.size(); ++place) {
            if (_perks[place].section == section) {
                places.push_back(place);
            }
        }
        return places;
    }

    /**
     * The places of the perks of a section, or of every section, whose names the query finds; every one of them for
     * an empty query.
     */
    std::vector<std::size_t> PerkChart::find(const std::optional<std::size_t> section, const search::SearchQuery& query) const
    {
        std::vector<std::size_t> places;
        for (std::size_t place = 0; place < _perks.size(); ++place) {
            const auto& perk = _perks[place];
            if ((!section || perk.section == *section) && (query.empty() || search::matches(query, perk.folded))) {
                places.push_back(place);
            }
        }
        return places;
    }

    /**
     * A perk by its first rank's plugin and local form ID, null where the chart has none.
     */
    const Perk* PerkChart::findPerk(const std::string_view plugin, const std::uint32_t localId) const
    {
        const auto found = std::ranges::find_if(_perks, [&](const Perk& perk) {
            return perk.localId == localId && perk.plugin == plugin;
        });
        return found == _perks.end() ? nullptr : &*found;
    }
}
