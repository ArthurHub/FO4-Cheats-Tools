#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::navigation
{
    // the most UTF-8 characters a bookmark's name has, as the Name field takes them
    inline constexpr std::size_t BOOKMARK_NAME_MAX_LENGTH = 40;

    // the eight points of the compass from the north, clockwise, as the strings name them (`bookmarks.facing.<point>`)
    inline constexpr std::array<std::string_view, 8> COMPASS_POINTS{ "north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest" };

    /**
     * A named place: the cell (an interior) or worldspace (an exterior) by its plugin and local form ID, the place's name
     * as it was when saved, the position, the player's heading in degrees, and when it was saved, the computer's local
     * time as `YYYY-MM-DDTHH:MM:SS`.
     */
    struct Bookmark
    {
        std::string name;
        std::string plugin;
        std::uint32_t localId = 0;
        std::string place;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float heading = 0.0f;
        std::string saved;
    };

    /**
     * Whether a bookmark's Go can run: its place is in the load order, its plugin is not loaded, or its plugin is loaded
     * without the place (an interior cell or a worldspace by that form).
     */
    enum class BookmarkPlace : std::uint8_t
    {
        Available,
        PluginMissing,
        PlaceMissing,
    };

    /**
     * What a read of the bookmarks file gave: the bookmarks in its order, how many it left out for missing what they
     * need, and what was wrong where the file is not TOML or cannot be read, with no bookmarks then.
     */
    struct BookmarksRead
    {
        std::vector<Bookmark> bookmarks;
        int skipped = 0;
        std::string error;
    };

    std::string cleanBookmarkName(std::string_view name);
    bool sameBookmarkName(std::string_view a, std::string_view b);
    std::optional<std::size_t> findBookmark(const std::vector<Bookmark>& bookmarks, std::string_view name);
    std::string uniqueBookmarkName(const std::vector<Bookmark>& bookmarks, std::string_view name);
    std::string placeTimeName(std::string_view place, std::string_view date, int hour, int minute);
    std::vector<std::size_t> newestFirst(const std::vector<Bookmark>& bookmarks);
    std::string_view compassPoint(float heading);
}
