#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "actions/Action.h"
#include "navigation/MarkerList.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::navigation
{
    /**
     * What Navigation » Map markers asks of the game, which a test gives without one.
     */
    struct MapMarkersHost
    {
        // the load order's map markers, read on the first call; null before the game's data is loaded
        std::function<const cheats_tools::navigation::MarkerList*()> markers;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
    };

    /**
     * Navigation » Map markers, as the design system's MapMarkersPage: From and Filter (All, Enabled, Discovered,
     * Visited) under a folding heading at the top of the list of the markers of that worldspace and filter, scrolling with it; the
     * panel's search narrows the list.
     * With All worldspaces the markers are in a folding section per worldspace; with one, in one section with no
     * heading. Each marker is a row with Go, and a tag while the map does not show it (Not discovered) or it has no fast
     * travel (Not visited), with its button before Go (Discover, Visit).
     */
    class MapMarkersView : public ui::PageView
    {
    public:
        explicit MapMarkersView(MapMarkersHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _list.markStale();
        }

        // From's choice: 0 for All worldspaces, else a worldspace's place in the list plus one
        void setFrom(std::size_t from);

        [[nodiscard]] std::size_t from() const
        {
            return _from;
        }

        // Filter's choice: its place in MARKER_FILTER_IDS
        void setFilter(std::size_t filter);

        [[nodiscard]] std::size_t filter() const
        {
            return _filter;
        }

        // the places of the markers the list shows, in its order, as it last took them
        // how many entries the search finds with every filter at All, while the filters chosen find none; 0 otherwise
        [[nodiscard]] std::size_t matchesElsewhere() const
        {
            return _matchesElsewhere;
        }

        [[nodiscard]] const std::vector<std::size_t>& shownMarkers() const
        {
            return _shown;
        }

    private:
        /**
         * A section of the list: a worldspace's place, and its markers that the list shows.
         */
        struct Section
        {
            std::size_t worldspace = 0;
            std::vector<std::size_t> markers;
        };

        void refresh(const cheats_tools::navigation::MarkerList& list);
        std::string choiceName() const;
        std::string worldspaceId(const cheats_tools::navigation::MarkerList& list) const;
        std::optional<ui::PointedRow> drawFiltersHeading(const ImVec2& pos, float width);
        std::optional<ui::PointedRow> drawFrom(const cheats_tools::navigation::MarkerList& list, const ImVec2& pos);
        std::optional<ui::PointedRow> drawFilter(const ImVec2& pos);
        std::optional<ui::PointedRow> drawMarker(const cheats_tools::navigation::MarkerList& list, std::size_t place);

        MapMarkersHost _host;
        std::size_t _from = 0;
        std::size_t _filter = 0;

        // the list's query, sections and folds; and the markers of From that match the query, in the list's order, by
        // section, and From's texts, taken again as one of those or the list changes
        ui::SectionedList _list;
        std::vector<std::size_t> _shown;
        std::vector<Section> _sections;
        std::vector<std::string> _fromNames;
        std::vector<std::string> _fromCounts;
        std::vector<std::string> _filterNames;
        std::vector<std::string> _filterCounts;
        const cheats_tools::navigation::MarkerList* _shownList = nullptr;
        // how many entries the search finds with every filter at All while the filters chosen find none, which the empty
        // list tells, as the area list counts them
        std::size_t _matchesElsewhere = 0;

        // whether the filters are folded, kept for the session
        bool _filtersFolded = false;

        // the last press's marker (Go, Discover or Visit) and its result, its mark on the row until it is read
        std::optional<std::size_t> _resultMarker;
        ui::RowResult _result;
    };
}
