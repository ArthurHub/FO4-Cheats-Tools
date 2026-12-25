#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "navigation/CellIndex.h"
#include "ui/ActionRows.h"
#include "ui/EditRow.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::navigation
{
    /**
     * What Navigation » Cells asks of the game, which a test gives without one.
     */
    struct CellsHost
    {
        // the load order's cells; null before the game's data is loaded and while they are read
        std::function<const cheats_tools::navigation::CellIndex*()> index;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
    };

    /**
     * Navigation » Cells, as the design system's CellsPage: From and Type at the top of the list of the cells of that
     * plugin and type, scrolling with it, in folding sections: By square, a worldspace's square chosen by its X and Y,
     * folded at first and left out of a search; the interiors; and the exteriors with an editor ID. The panel's search
     * narrows the list by name, editor ID or form ID. Each cell is a row with Go.
     */
    class CellsView : public ui::PageView
    {
    public:
        explicit CellsView(CellsHost host);

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _browser.markStale();
        }

        void setSource(std::optional<std::size_t> plugin);
        void setKind(std::optional<cheats_tools::navigation::CellKind> kind);

        /**
         * A section of the list: its id, a kind's or `square`, and its cells' places in the index, none for By square.
         */
        struct Section
        {
            std::string id;
            std::vector<std::size_t> cells;
        };

        // the sections as the list last took them
        [[nodiscard]] const std::vector<Section>& sections() const
        {
            return _sections;
        }

    private:
        void refresh(const cheats_tools::navigation::CellIndex& index);
        ui::FilterLead lead();
        std::optional<ui::PointedRow> drawCell(const cheats_tools::navigation::CellIndex& index, std::size_t place);
        std::optional<ui::PointedRow> drawSquareRow(const cheats_tools::navigation::CellIndex& index, std::size_t section, std::size_t row);
        std::optional<ui::PointedRow> drawWorldspace(const cheats_tools::navigation::CellIndex& index);
        std::optional<ui::PointedRow> drawCoordinate(const cheats_tools::navigation::CellIndex& index, ui::ListRow place, bool isX);
        std::optional<ui::PointedRow> drawGoSquare(const cheats_tools::navigation::CellIndex& index);
        void setWorldspace(const cheats_tools::navigation::CellIndex& index, std::size_t world);

        CellsHost _host;
        // the plugin and the kind listed, every one with none
        std::optional<std::size_t> _plugin;
        std::optional<cheats_tools::navigation::CellKind> _kind;

        // the worldspace chosen under By square, by its place in the index's, and the square
        std::size_t _world = 0;
        cheats_tools::navigation::Square _square;

        // the From and Type lists' options (each what it chooses, its name and its count), taken again with the rows
        std::vector<std::optional<std::size_t>> _sourceOptions;
        std::vector<std::string> _sourceNames;
        std::vector<std::string> _sourceCounts;
        std::vector<std::optional<cheats_tools::navigation::CellKind>> _kindOptions;
        std::vector<std::string> _kindNames;
        std::vector<std::string> _kindCounts;

        ui::FilteredList _browser{ { .filters = "cells.filters",
            .options = "",
            .section = "cells.section",
            .notReadYet = "cells.notReadYet",
            .nothingHere = "cells.nothingHere",
            .nothingMatches = "cells.nothingMatches",
            .matchesElsewhere = "cells.matchesElsewhere" } };
        std::vector<Section> _sections;
        std::size_t _listed = 0;
        ui::TypedRow _typed;

        // the last Go's cell and result, its mark on the row until it is read
        ui::RowResults _results;
    };
}
