#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "actions/Action.h"
#include "navigation/TestCells.h"
#include "search/Search.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::navigation
{
    /**
     * What Navigation » Test cells asks of the game, which a test gives without one.
     */
    struct TestCellsHost
    {
        // whether the load order has a test cell's plugin; false before the game's data is loaded
        std::function<bool(const cheats_tools::navigation::TestCell& cell)> loaded;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
    };

    /**
     * Navigation » Test cells, as the design system's TestCellsPage: the test cells of the mod's table whose plugin the
     * load order has, which the panel's search narrows, under a folding heading per plugin where more than one plugin's
     * are listed. Each is a row with its editor ID, Go and the star; the help line says what the cell is for.
     */
    class TestCellsView : public ui::PageView
    {
    public:
        explicit TestCellsView(TestCellsHost host);

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _list.markStale();
        }

        // the places in TEST_CELLS of the cells the list shows, in its order, as it last took them
        [[nodiscard]] const std::vector<std::size_t>& shownCells() const
        {
            return _shown;
        }

    private:
        /**
         * A section of the list: a plugin, and its cells that the list shows.
         */
        struct Section
        {
            std::string plugin;
            std::vector<std::size_t> cells;
        };

        void refresh();
        std::vector<std::size_t> find(const search::SearchQuery& query) const;
        std::optional<ui::PointedRow> drawCell(std::size_t place);

        TestCellsHost _host;

        // each cell's editor ID as words (search::identifierWords), folded once
        std::vector<search::FoldedName> _folded;

        // the list's query, sections and folds; and the cells it shows, by plugin, taken again as the query changes or
        // the page is shown
        ui::SectionedList _list;
        std::vector<std::size_t> _shown;
        std::vector<Section> _sections;

        // the last Go's cell and result, its mark on the row until it is read
        std::optional<std::size_t> _resultCell;
        ui::RowResult _result;
    };
}
