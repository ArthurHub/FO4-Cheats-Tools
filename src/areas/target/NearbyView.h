#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "target/NearbyList.h"
#include "ui/ActionRows.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::target
{
    /**
     * What Target » Nearby asks of the game, which a test gives without one.
     */
    struct NearbyHost
    {
        // the form ID of what is picked, 0 while nothing is
        std::function<std::uint32_t()> picked;
        // the references near the player now; none while no game is loaded
        std::function<std::optional<std::vector<cheats_tools::target::NearbyRecord>>()> scan;
        // whether Point takes what is not seen too, and sets it for the session
        std::function<bool()> unseenToo;
        std::function<void(bool on)> setUnseenToo;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
    };

    /**
     * Target » Nearby, under the target bar: the references near the player, nearest first, in a folding section per kind,
     * each with Pick, under Kinds, Within and the options to list the disabled ones too and to point at what is not seen. The list is scanned again as the page is shown and each second after, but not while the ray is on it or a dropdown is
     * open, so a row stays under the ray.
     */
    class NearbyView : public ui::PageView
    {
    public:
        explicit NearbyView(NearbyHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _browser.markStale();
        }

        void setFilter(const cheats_tools::target::NearbyFilter& filter);

        [[nodiscard]] const cheats_tools::target::NearbyFilter& filter() const
        {
            return _filter;
        }

        // the references the list shows, by form ID, in its order, as it last took them
        [[nodiscard]] std::vector<std::uint32_t> shownReferences() const;

    private:
        void scan();
        void refresh();
        std::string choiceName() const;
        ui::FilterLead lead();
        std::optional<ui::PointedRow> drawReference(std::size_t place);

        NearbyHost _host;
        cheats_tools::target::NearbyFilter _filter;

        // the references as the last scan found them, none before the first or with no game loaded, the scan's number and
        // its time, ImGui's; whether the next frame scans again; and the pick's form ID, 0 for none, as the frame began
        std::optional<cheats_tools::target::NearbyList> _list;
        std::uint32_t _revision = 0;
        double _scannedAt = 0.0;
        bool _scanNow = true;
        std::uint32_t _pickedId = 0;

        // the list under its filters, and what it shows: the references by kind, and the filters' texts, taken again as a
        // filter, the query or the scan changes. A scan alone leaves the list where it is scrolled
        ui::FilteredList _browser{ { .filters = "nearby.filters",
            .options = "nearby.options",
            .section = "nearby.section",
            .notReadYet = "nearby.noGame",
            .nothingHere = "nearby.none",
            .nothingMatches = "nearby.nothingMatches",
            .matchesElsewhere = "nearby.matchesElsewhere" } };
        std::vector<cheats_tools::target::NearbySection> _sections;
        std::vector<std::string> _kindNames;
        std::vector<std::string> _kindCounts;
        std::vector<std::string> _withinNames;
        std::vector<std::string> _withinCounts;

        // the last pick's row and its result, its mark on the row until it is read
        ui::RowResults _results;
    };
}
