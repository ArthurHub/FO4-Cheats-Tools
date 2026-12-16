#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "search/Search.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::player
{
    // the chart's sections: the SPECIAL stats in the game's order, then Other
    inline constexpr std::size_t SPECIAL_COUNT = 7;
    inline constexpr std::size_t OTHER_SECTION = SPECIAL_COUNT;
    inline constexpr std::size_t SECTION_COUNT = SPECIAL_COUNT + 1;

    // the sections' ids, as the panel's texts and devbench name them
    inline constexpr std::array<std::string_view, SECTION_COUNT> SECTION_IDS{ "strength", "perception", "endurance", "charisma", "intelligence", "agility", "luck", "other" };

    /**
     * One perk record as the game's data has it, which is one rank of a perk: its form, plugin and place in the load
     * order, its flags, the level it needs, the next rank's form, and the SPECIAL its conditions require (0 for
     * Strength to 6 for Luck) with the value, where they require one.
     */
    struct PerkRecord
    {
        std::uint32_t formId = 0;
        std::string plugin;
        std::uint32_t localId = 0;
        std::size_t pluginRank = 0;
        std::string name;
        bool playable = false;
        bool hidden = false;
        int level = 0;
        std::optional<std::uint32_t> next;
        std::optional<std::size_t> special;
        int specialValue = 0;
    };

    /**
     * A perk of the chart: its first rank's name, plugin and local form ID, its section, the SPECIAL value its first rank
     * needs, and the form of each rank, first to last, with the level it needs.
     */
    struct Perk
    {
        std::string name;
        std::string plugin;
        std::uint32_t localId = 0;
        std::size_t section = OTHER_SECTION;
        int specialValue = 0;
        std::vector<std::uint32_t> ranks;
        std::vector<int> levels;
        search::FoldedName folded;
    };

    /**
     * The perk chart of the load order, built once from its perk records: the perks by section in the chart's order,
     * found by name or by form.
     */
    class PerkChart
    {
    public:
        PerkChart() = default;
        explicit PerkChart(const std::vector<PerkRecord>& records);

        [[nodiscard]] const std::vector<Perk>& perks() const
        {
            return _perks;
        }

        [[nodiscard]] std::vector<std::size_t> section(std::size_t section) const;
        [[nodiscard]] std::vector<std::size_t> find(std::optional<std::size_t> section, const search::SearchQuery& query) const;
        [[nodiscard]] const Perk* findPerk(std::string_view plugin, std::uint32_t localId) const;

    private:
        std::vector<Perk> _perks;
    };
}
