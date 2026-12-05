#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "actions/Action.h"
#include "player/PerkChart.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::player
{
    /**
     * What Player » Perks asks of the game, which a test gives without one.
     */
    struct PerksHost
    {
        // the load order's perk chart, read on the first call; null before the game's data is loaded
        std::function<const cheats_tools::player::PerkChart*()> chart;
        // the player's rank of a perk; none while no player is loaded
        std::function<std::optional<int>(const cheats_tools::player::Perk& perk)> rank;
        // runs a rank set as a value's change (the panel's runValue): a done change tells nothing, the row's result given
        ui::RowRunner run;
        // a rank's text as the game shows it, by the rank's form; empty where it has none
        std::function<std::string(std::uint32_t formId)> rankText;
    };

    // how long a row shows the rank it set while the game's reads the one before (a removal lands on a later frame)
    inline constexpr double SET_RANK_SECONDS = 1.0;

    /**
     * Player » Perks, as the design system's PerksPage: the perk chart in sections folding by SPECIAL, then Other, each
     * with how many perks it has, which the panel's search narrows. A perk of more than one rank is a slider from 0 to
     * its ranks, its value "rank / ranks"; a perk of one rank is a switch. A rank set costs no perk points.
     */
    class PerksView : public ui::PageView
    {
    public:
        explicit PerksView(PerksHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _list.markStale();
        }

        // the places of the perks the list shows, in its order, as it last took them
        [[nodiscard]] const std::vector<std::size_t>& shownPerks() const
        {
            return _shown;
        }

    private:
        /**
         * A section of the list: the chart's section, and its perks that the query finds.
         */
        struct Section
        {
            std::size_t section = 0;
            std::vector<std::size_t> perks;
        };

        /**
         * A rank a row set, and when, which it shows until the game's read agrees or the time is up.
         */
        struct SetRank
        {
            int rank = 0;
            double time = 0.0;
        };

        void refresh(const cheats_tools::player::PerkChart& chart);
        std::optional<ui::PointedRow> drawPerk(const cheats_tools::player::PerkChart& chart, std::size_t place, float width);
        std::optional<int> shownRank(const cheats_tools::player::Perk& perk, std::size_t place);
        void setRank(const cheats_tools::player::Perk& perk, std::size_t place, int rank);
        std::string help(const cheats_tools::player::Perk& perk, int rank) const;

        PerksHost _host;

        // the list's query, sections and folds; and the perks of each section that the query finds, and all of them in
        // the list's order, taken again as the query or the chart changes
        ui::SectionedList _list;
        std::vector<Section> _sections;
        std::vector<std::size_t> _shown;
        const cheats_tools::player::PerkChart* _shownChart = nullptr;

        // the ranks rows set, by the perk's place, until the game's read agrees
        std::map<std::size_t, SetRank> _setRanks;

        // the last change a row did not make, its mark on the row until it is read
        std::optional<std::size_t> _resultPerk;
        ui::RowResult _result;
    };
}
