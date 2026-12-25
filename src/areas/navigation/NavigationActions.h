#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "navigation/Bookmarks.h"
#include "navigation/MarkerList.h"
#include "navigation/TestCells.h"

namespace cheats_tools::areas::navigation
{
    // the moves, persistent: to a map marker (`marker`, its reference), a test cell (`cell`, its editor ID in the
    // table), and a cell or worldspace's position (`place`, `x`, `y`, `z`, `heading` in degrees)
    inline constexpr auto GO_MARKER = "navigation.goMarker";
    inline constexpr auto GO_TEST_CELL = "navigation.goTestCell";
    inline constexpr auto GO_POSITION = "navigation.goPosition";
    // one marker (`marker`, its reference) shown on the map, and with Visit for fast travel too, persistent: a marker
    // row's Discover and Visit
    inline constexpr auto DISCOVER_MARKER = "navigation.discoverMarker";
    inline constexpr auto VISIT_MARKER = "navigation.visitMarker";
    // the markers listed shown on the map, and with Enable for fast travel too, persistent: `worldspace`, `filter` (all,
    // enabled, discovered, visited) and `query`
    inline constexpr auto SHOW_MARKERS = "navigation.showMarkers";
    inline constexpr auto ENABLE_MARKERS = "navigation.enableMarkers";
    // the bookmarks, persistent, the mod's own file: Bookmark here (`name`, empty for the place, the date and the time), and a
    // bookmark's Go and Remove (`name`)
    inline constexpr auto BOOKMARK = "navigation.bookmark";
    inline constexpr auto GO_BOOKMARK = "navigation.goBookmark";
    inline constexpr auto REMOVE_BOOKMARK = "navigation.removeBookmark";

    // the moves to a cell, persistent: into an interior (`cell`), and to a square of a worldspace (`worldspace`, `x`, `y`)
    inline constexpr auto GO_CELL = "navigation.goCell";
    inline constexpr auto GO_SQUARE = "navigation.goSquare";

    // the move to the spot the player points at, persistent
    inline constexpr auto GO_POINTED = "navigation.goPointed";

    // the actions that move the player, each of which minimizes the panel as it is done
    inline constexpr std::array<std::string_view, 7> MOVES{ GO_MARKER, GO_TEST_CELL, GO_POSITION, GO_BOOKMARK, GO_CELL, GO_SQUARE, GO_POINTED };

    void registerNavigationActions(actions::ActionRegistry& registry, const std::filesystem::path& bookmarksFile);
    void setGameDataLoaded();
    void onSessionLoaded();
    bool testCellLoaded(const cheats_tools::navigation::TestCell& cell);
    cheats_tools::navigation::BookmarkPlace bookmarkPlace(const cheats_tools::navigation::Bookmark& bookmark);
    cheats_tools::navigation::MarkerList* markerList();
    nlohmann::json readMarkers(const nlohmann::json& args);
    nlohmann::json readPosition();
    std::string placeNameHere();
    std::string moveBlocked();
}
