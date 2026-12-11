#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "ui/Navigation.h"

using namespace cheats_tools::ui;

namespace
{
    /**
     * Two areas: Player with Cheats and Character, and Inspect with one page.
     */
    std::vector<Area> twoAreas()
    {
        return { { .id = "player", .pages = { { .id = "cheats" }, { .id = "character" } } }, { .id = "inspect", .pages = { { .id = "inspect" } } } };
    }
}

TEST_CASE("Navigation: opens on the front page, and an area opens its first page")
{
    const auto areas = twoAreas();
    Navigation navigation;

    CHECK(navigation.selection().isFrontPage());
    CHECK(navigation.openArea(areas, 0));
    CHECK(navigation.selection() == Selection{ .area = 0, .page = 0 });
    CHECK_FALSE(navigation.openArea(areas, 0));
    CHECK(navigation.openPage(areas, 0, 1));
    CHECK(navigation.selection() == Selection{ .area = 0, .page = 1 });
}

TEST_CASE("Navigation: a place out of the list changes nothing")
{
    const auto areas = twoAreas();
    Navigation navigation;

    CHECK_FALSE(navigation.openArea(areas, 2));
    CHECK_FALSE(navigation.openPage(areas, 1, 1));
    CHECK(navigation.selection().isFrontPage());
}

TEST_CASE("Navigation: Back goes to the area's first page, then the front page, then closes")
{
    const auto areas = twoAreas();
    Navigation navigation;
    navigation.openPage(areas, 0, 1);

    CHECK(navigation.back());
    CHECK(navigation.selection() == Selection{ .area = 0, .page = 0 });
    CHECK(navigation.back());
    CHECK(navigation.selection().isFrontPage());
    CHECK_FALSE(navigation.back());
}

TEST_CASE("Navigation: a selection whose page is gone after the areas change is the front page")
{
    auto areas = twoAreas();
    Navigation navigation;
    navigation.openPage(areas, 0, 1);

    navigation.fit(areas);
    CHECK(navigation.selection() == Selection{ .area = 0, .page = 1 });

    areas[0].pages.pop_back();
    navigation.fit(areas);
    CHECK(navigation.selection().isFrontPage());
}

TEST_CASE("Navigation: a page opens a page under it, which Back and opening the page itself leave")
{
    const auto areas = twoAreas();
    Navigation navigation;

    CHECK_FALSE(navigation.openChild());
    navigation.openPage(areas, 0, 1);
    CHECK(navigation.openChild());
    CHECK(navigation.selection() == Selection{ .area = 0, .page = 1, .child = true });
    CHECK_FALSE(navigation.openChild());

    CHECK(navigation.back());
    CHECK(navigation.selection() == Selection{ .area = 0, .page = 1 });

    navigation.openChild();
    CHECK(navigation.openPage(areas, 0, 1));
    CHECK(navigation.selection() == Selection{ .area = 0, .page = 1 });
    navigation.openChild();
    CHECK(navigation.openFrontPage());
    CHECK(navigation.selection().isFrontPage());
}
