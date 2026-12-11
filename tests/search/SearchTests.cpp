#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "search/Search.h"

using namespace cheats_tools::search;

namespace
{
    /**
     * Player with Cheats (God mode, No clip) and Character (Carry weight), and Developer with Session (Where am I).
     */
    std::vector<SearchArea> areas()
    {
        return { { .name = "Player",
                     .pages = { { .name = "Cheats", .rows = { { .place = 0, .name = "God mode" }, { .place = 2, .name = "No clip" } } },
                         { .name = "Character", .rows = { { .place = 0, .name = "Carry weight" } } } } },
            { .name = "Developer", .pages = { { .name = "Session", .rows = { { .place = 0, .name = "Where am I" } } } } } };
    }
}

TEST_CASE("An editor ID is searched by its words, split at case and digits, its matches in its own bytes")
{
    CHECK(identifierWords("DebugRange") == "Debug Range");
    CHECK(identifierWords("QASmoke") == "QA Smoke");
    CHECK(identifierWords("zUnusedCellar02") == "z Unused Cellar 02");
    CHECK(identifierWords("CTEST") == "CTEST");
    CHECK(identifierWords("testau") == "testau");
    CHECK(identifierWords("TestCory01") == "Test Cory 01");

    CHECK(matchIdentifierRanges(SearchQuery("range"), "DebugRange") == std::vector<TextRange>{ { 5, 10 } });
    CHECK(matchIdentifierRanges(SearchQuery("unused cellar"), "zUnusedCellar02") == std::vector<TextRange>{ { 1, 7 }, { 7, 13 } });
    CHECK(matchIdentifierRanges(SearchQuery("02"), "zUnusedCellar02") == std::vector<TextRange>{ { 13, 15 } });
    CHECK(matchIdentifierRanges(SearchQuery("ange"), "DebugRange").empty());
}

TEST_CASE("Search: an empty query finds nothing")
{
    const auto found = searchAreas(areas(), SearchQuery(""));

    CHECK(found.areas.empty());
    CHECK(found.count == 0);
}

TEST_CASE("Search: finds the rows that match, with their pages and areas")
{
    const auto found = searchAreas(areas(), SearchQuery("clip"));

    REQUIRE(found.areas.size() == 1);
    CHECK(found.count == 1);
    const auto page = found.page(0, 0);
    REQUIRE(page);
    CHECK(page->rows == std::vector<std::size_t>{ 2 });
    CHECK_FALSE(page->byName);
    CHECK(found.page(0, 1) == nullptr);
    CHECK(found.area(1) == nullptr);
}

TEST_CASE("Search: a word may match the row's page or area, if another matches the row")
{
    CHECK(searchAreas(areas(), SearchQuery("cheats god")).count == 1);
    CHECK(searchAreas(areas(), SearchQuery("player weight")).count == 1);
    // no word in the row's own name
    CHECK(searchAreas(areas(), SearchQuery("session developer")).page(1, 0)->byName);
}

TEST_CASE("Search: a page or an area found by its name shows all its rows")
{
    const auto byPage = searchAreas(areas(), SearchQuery("cheats"));
    REQUIRE(byPage.page(0, 0));
    CHECK(byPage.page(0, 0)->byName);
    CHECK(byPage.page(0, 0)->rows == std::vector<std::size_t>{ 0, 2 });

    const auto byArea = searchAreas(areas(), SearchQuery("dev"));
    REQUIRE(byArea.area(1));
    CHECK(byArea.area(1)->pages.size() == 1);
    CHECK(byArea.count == 1);
}

TEST_CASE("Search: a row that matches keeps its area's other pages out")
{
    const auto found = searchAreas(areas(), SearchQuery("player god"));

    REQUIRE(found.area(0));
    CHECK(found.area(0)->pages.size() == 1);
    CHECK(found.count == 1);
}

TEST_CASE("Search: a page shows with the entries of its view that match, which its counts add")
{
    std::vector<SearchArea> withView{ { .name = "Items", .pages = { { .name = "Browser", .viewCount = 14 } } } };
    const auto found = searchAreas(withView, SearchQuery("rifle"));

    REQUIRE(found.page(0, 0));
    CHECK(found.page(0, 0)->count() == 14);
    CHECK_FALSE(found.page(0, 0)->byName);
    CHECK(found.count == 14);
    withView[0].pages[0].viewCount = 0;
    CHECK(searchAreas(withView, SearchQuery("rifle")).areas.empty());
}

TEST_CASE("Search: a query of four to eight hex digits is a form ID, its leading zeros optional")
{
    CHECK(formIdQuery("1ED2F") == 0x1ED2Fu);
    CHECK(formIdQuery("0001ed2f") == 0x1ED2Fu);
    CHECK(formIdQuery(" 0001ED2F ") == 0x1ED2Fu);
    CHECK(formIdQuery("FF000802") == 0xFF000802u);
    CHECK(formIdQuery("dead") == 0xDEADu);
    CHECK_FALSE(formIdQuery("1ED"));
    CHECK_FALSE(formIdQuery("1ED2F0000"));
    CHECK_FALSE(formIdQuery("MQ102"));
    CHECK_FALSE(formIdQuery("1E D2F"));
    CHECK_FALSE(formIdQuery("0x1ED2F"));
    CHECK_FALSE(formIdQuery("   "));
}
