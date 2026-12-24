#include "NavigationModule.h"

#include "BookmarksFile.h"
#include "Config.h"
#include "NavigationActions.h"
#include "tool/DevBenchTool.h"

namespace cheats_tools::areas::navigation
{
    /**
     * Registers the area's actions, and makes the views of Map markers, Bookmarks and Test cells over the game. A
     * bookmark's row runs through the panel, as a row of a page does.
     */
    NavigationModule::NavigationModule(const ModuleContext& context)
        : AreaModule(context)
    {
        registerNavigationActions(context.registry, modFolder() / BOOKMARKS_FILE);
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
    }

    /**
     * Navigation: Map markers, Bookmarks, Test cells.
     */
    ui::Area NavigationModule::panelArea() const
    {
        return { .id = "navigation",
            .pages = { { .id = "markers", .view = _markersView }, { .id = "bookmarks", .view = _bookmarksView }, { .id = "testCells", .view = _testCellsView } } };
    }

    /**
     * The navigation queries: the map markers, and where the player is.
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
     * The map markers may be read from now on.
     */
    void NavigationModule::onGameDataLoaded()
    {
        setGameDataLoaded();
    }

    /**
     * Reads the map markers, so the search finds them.
     */
    void NavigationModule::onSearchStarted()
    {
        markerList();
    }

    /**
     * The map markers are read again on the next ask, as their flags are the save's.
     */
    void NavigationModule::onSessionLoaded()
    {
        navigation::onSessionLoaded();
    }
}
