#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "navigation/Bookmarks.h"

using namespace cheats_tools::navigation;

namespace
{
    /**
     * A bookmark with only a name and when it was saved.
     */
    Bookmark named(const std::string& name, const std::string& saved = "2026-11-28T09:41:00")
    {
        return { .name = name, .plugin = "Fallout4.esm", .localId = 0x3C, .saved = saved };
    }
}

TEST_CASE("Bookmarks: a name is trimmed, loses its control characters and is cut at its most characters")
{
    CHECK(cleanBookmarkName("  Corvega roof \t ") == "Corvega roof");
    CHECK(cleanBookmarkName("Line\nbreak") == "Linebreak");
    CHECK(cleanBookmarkName("   ").empty());
    CHECK(cleanBookmarkName(std::string(50, 'a')) == std::string(BOOKMARK_NAME_MAX_LENGTH, 'a'));
    // characters are counted, not bytes: 41 two-byte é cut at 40
    std::string accents;
    for (int i = 0; i < 41; ++i) {
        accents += "\xC3\xA9";
    }
    CHECK(cleanBookmarkName(accents).size() == BOOKMARK_NAME_MAX_LENGTH * 2);
}

TEST_CASE("Bookmarks: names are one bookmark's with case and accents ignored, and a taken one gets a number")
{
    const std::vector bookmarks{ named("Corvega roof"), named("Corvega roof 2"), named("Café") };

    CHECK(sameBookmarkName("corvega ROOF", "Corvega roof"));
    CHECK(findBookmark(bookmarks, "cafe") == 2);
    CHECK_FALSE(findBookmark(bookmarks, "Corvega"));
    CHECK(uniqueBookmarkName(bookmarks, "Lighting test") == "Lighting test");
    CHECK(uniqueBookmarkName(bookmarks, "corvega roof") == "corvega roof 3");
    CHECK(uniqueBookmarkName(bookmarks, "CAFE") == "CAFE 2");
}

TEST_CASE("Bookmarks: one saved with no name is named for its place, the date and the time")
{
    CHECK(placeTimeName("Corvega Assembly Plant", "28 Nov", 9, 41) == "Corvega Assembly Plant - 28 Nov 09:41");
}

TEST_CASE("Bookmarks: the newest first, those saved at once in the file's order")
{
    const std::vector bookmarks{ named("Old", "2026-11-01T10:00:00"),
        named("New", "2026-11-30T08:00:00"),
        named("Same A", "2026-11-15T12:00:00"),
        named("Same B", "2026-11-15T12:00:00"),
        named("No date", "") };

    CHECK(newestFirst(bookmarks) == std::vector<std::size_t>{ 1, 2, 3, 0, 4 });
}

TEST_CASE("Bookmarks: a heading is told as the nearest of the eight points of the compass")
{
    CHECK(compassPoint(0.0f) == "north");
    CHECK(compassPoint(22.0f) == "north");
    CHECK(compassPoint(23.0f) == "northeast");
    CHECK(compassPoint(90.0f) == "east");
    CHECK(compassPoint(180.0f) == "south");
    CHECK(compassPoint(270.0f) == "west");
    CHECK(compassPoint(350.0f) == "north");
    CHECK(compassPoint(-90.0f) == "west");
    CHECK(compassPoint(720.0f + 135.0f) == "southeast");
}
