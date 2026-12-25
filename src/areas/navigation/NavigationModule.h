#pragma once

#include <memory>

#include "BookmarksView.h"
#include "CellsView.h"
#include "MapMarkersView.h"
#include "TestCellsView.h"
#include "areas/AreaModule.h"

namespace cheats_tools::areas::navigation
{
    /**
     * Navigation: the moves, the map markers' flags and the bookmarks, the views of its four pages, and the map markers,
     * read once the game's data is loaded.
     */
    class NavigationModule : public AreaModule
    {
    public:
        explicit NavigationModule(const ModuleContext& context);
        ui::Area panelArea() const override;
        void addQueries(tool::DevBenchTool& tool) override;
        void onGameDataLoaded() override;
        void onSearchStarted() override;
        void onSessionLoaded() override;

    private:
        std::shared_ptr<MapMarkersView> _markersView;
        std::shared_ptr<BookmarksView> _bookmarksView;
        std::shared_ptr<TestCellsView> _testCellsView;
        std::shared_ptr<CellsView> _cellsView;
    };
}
