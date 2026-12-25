#include "NavigationModule.h"

#include "BookmarksFile.h"
#include "Cells.h"
#include "Config.h"
#include "NavigationActions.h"
#include "tool/DevBenchTool.h"

namespace cheats_tools::areas::navigation
{
    /**
     * Registers the area's actions, and makes the views of its pages over the game. A
     * bookmark's row runs through the panel, as a row of a page does.
     */
    NavigationModule::NavigationModule(const ModuleContext& context)
        : AreaModule(context)
    {
        registerNavigationActions(context.registry, modFolder() / BOOKMARKS_FILE);
        registerCellActions(context.registry);
        _markersView = std::make_shared<MapMarkersView>(MapMarkersHost{ .markers =
                                                                            [] {
                                                                                return markerList();
                                                                            },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                } });
        _bookmarksView = std::make_shared<BookmarksView>(BookmarksHost{ .read =
                                                                            [] {
                                                                                return readBookmarks(modFolder() / BOOKMARKS_FILE);
                                                                            },
            .place =
                [](const cheats_tools::navigation::Bookmark& bookmark) {
                    return bookmarkPlace(bookmark);
                },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                } });
        _testCellsView = std::make_shared<TestCellsView>(TestCellsHost{ .loaded =
                                                                            [](const cheats_tools::navigation::TestCell& cell) {
                                                                                return testCellLoaded(cell);
                                                                            },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                } });
        _cellsView = std::make_shared<CellsView>(CellsHost{ .index =
                                                                [] {
                                                                    return cellIndex(common::Await::No);
                                                                },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                } });
    }

    /**
     * Navigation: Map markers, Bookmarks, Cells, Test cells.
     */
    ui::Area NavigationModule::panelArea() const
    {
        return { .id = "navigation",
            .pages = { { .id = "markers", .view = _markersView },
                { .id = "bookmarks", .view = _bookmarksView },
                { .id = "cells", .view = _cellsView },
                { .id = "testCells", .view = _testCellsView } } };
    }

    /**
     * The navigation queries: the map markers, the cells, and where the player is.
     */
    void NavigationModule::addQueries(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "markers",
            .summary = "markers lists the map markers by worldspace, gone to with run navigation.goMarker",
            .description = "the load order's map markers (read on the first call), by worldspace in load order, then by name: those of a worldspace that "
                           "a query finds. Answers total (how many match), unnamed (how many have no name and are left out), worldspaces (each "
                           "its id, name and count) and markers, each its name, plugin and localId (the form navigation.goMarker takes), worldspace "
                           "(its id), position, heading (degrees), shown, fastTravel and hidden (its flags now), pluginFlags (the same as its plugin "
                           "has them), icon (its number in RE::MARKER_TYPE) and disabled (its reference)",
            .arguments = { { "worldspace",
                               { { "type", "string" }, { "description", "markers: all (the default), or a worldspace's id as worldspaces lists it (Fallout4.esm:0x3C)" } } },
                { "query",
                    { { "type", "string" },
                        { "description",
                            "markers: words that each start a word of the name, or a form ID (four to eight hex digits, in this load order or within its plugin); none lists every "
                            "marker" } } },
                { "limit", { { "type", "integer" }, { "description", "markers: the most to list, 50 by default, up to 1000" } } } },
            .handler = [](const nlohmann::json& args) {
                return readMarkers(args);
            } });
        tool.addQuery({ .name = "cells",
            .summary = "cells lists the load order's cells, gone to with run navigation.goCell and navigation.goSquare",
            .description = "the load order's cells as Navigation » Cells lists them, every interior and the exteriors with an editor ID: total (how many the query "
                           "finds), interiors and exteriors (how many the plugin has) and cells (at most limit, in name order), each its formId, name, editorId, plugin and "
                           "localId (the cell navigation.goCell takes), kind, and an exterior's worldspace and square (the x and y navigation.goSquare takes); with worlds, "
                           "worldspaces too, each its editorId, name, plugin and localId (the worldspace navigation.goSquare takes), how many squares the plugins have a "
                           "cell at, and from and to, their least and most x and y",
            .arguments = { { "query", { { "type", "string" }, { "description", "cells: a search, as the page's: words of the name or the editor ID, or a form ID" } } },
                { "plugin", { { "type", "string" }, { "description", "cells: a plugin's file name, all at first" } } },
                { "type", { { "type", "string" }, { "description", "cells: interiors or exteriors, both at first" } } },
                { "worlds", { { "type", "boolean" }, { "description", "cells: true lists the worldspaces too" } } } },
            .handler = [](const nlohmann::json& args) {
                return readCells(args);
            } });
        tool.addQuery({ .name = "position",
            .summary = "position reads where the player is",
            .description = "where the player is: cell (name, formId, plugin, localId), interior, worldspace (the same, for an exterior), location "
                           "(its name), position, heading (degrees, 0 north), furniture (the reference the player sits in, null for none), "
                           "goBlocked (why Go refuses now, empty where it moves) and queuedMove (a move the game has yet to make)",
            .handler = [](const nlohmann::json&) {
                return readPosition();
            } });
    }

    /**
     * The map markers and the cells may be read from now on.
     */
    void NavigationModule::onGameDataLoaded()
    {
        setGameDataLoaded();
        setCellsLoaded();
    }

    /**
     * Reads the map markers, and starts the cells' read, so the search finds them.
     */
    void NavigationModule::onSearchStarted()
    {
        markerList();
        cellIndex(common::Await::No);
    }

    /**
     * The map markers are read again on the next ask, as their flags are the save's.
     */
    void NavigationModule::onSessionLoaded()
    {
        navigation::onSessionLoaded();
    }
}
