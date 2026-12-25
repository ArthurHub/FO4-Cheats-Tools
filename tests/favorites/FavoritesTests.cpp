#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "favorites/Favorites.h"

using namespace cheats_tools::favorites;
using cheats_tools::actions::FormRef;
using cheats_tools::actions::ParamValues;

namespace
{
    const FormRef STIMPAK{ .plugin = "Fallout4.esm", .localId = 0x023736 };

    Favorite stimpaks(const int count, std::string kept)
    {
        return { .action = "items.add", .params = { { "item", STIMPAK }, { "count", count } }, .name = "Stimpak", .kept = std::move(kept) };
    }
}

TEST_CASE("Favorites: the same parameters are the same names with the same values, a float within a part in ten thousand")
{
    const ParamValues place{ { "place", FormRef{ .plugin = "Fallout4.esm", .localId = 0x3C } }, { "x", 1000.0f }, { "heading", 90.0f } };

    CHECK(sameParams(place, ParamValues{ { "place", FormRef{ .plugin = "Fallout4.esm", .localId = 0x3C } }, { "x", 1000.04f }, { "heading", 90.0f } }));
    CHECK_FALSE(sameParams(place, ParamValues{ { "place", FormRef{ .plugin = "Fallout4.esm", .localId = 0x3C } }, { "x", 1001.0f }, { "heading", 90.0f } }));
    CHECK_FALSE(sameParams(place, ParamValues{ { "place", FormRef{ .plugin = "DLCCoast.esm", .localId = 0x3C } }, { "x", 1000.0f }, { "heading", 90.0f } }));
    CHECK_FALSE(sameParams(place, ParamValues{ { "place", FormRef{ .plugin = "Fallout4.esm", .localId = 0x3C } }, { "x", 1000.0f } }));
    CHECK_FALSE(sameParams(ParamValues{ { "count", 1 } }, ParamValues{ { "count", 1.0f } }));
    CHECK(sameParams({}, {}));
}

TEST_CASE("Favorites: a row's parameters find the favorite that has exactly them")
{
    const std::vector favorites{ stimpaks(25, "2026-12-01T10:00:00"), stimpaks(100, "2026-12-01T11:00:00"), Favorite{ .action = "player.godMode", .name = "God mode" } };

    CHECK(findFavorite(favorites, "items.add", { { "item", STIMPAK }, { "count", 100 } }) == 1u);
    CHECK_FALSE(findFavorite(favorites, "items.add", { { "item", STIMPAK }, { "count", 50 } }));
    CHECK(findFavorite(favorites, "player.godMode", {}) == 2u);
    CHECK_FALSE(findFavorite(favorites, "player.noClip", {}));
}

TEST_CASE("Favorites: one kept before its action took a parameter gets its default, one no action knows stays")
{
    using namespace cheats_tools::actions;
    ActionRegistry registry;
    registry.add({ .id = "items.addEach",
        .params = { { .name = "count", .type = ParamType::Int }, { .name = "slot", .type = ParamType::Int, .defaultValue = Value(0) } },
        .run = [](const Params&) {
            return ActionResult::done("");
        } });
    std::vector favorites{ Favorite{ .action = "items.addEach", .params = { { "count", 5 } } }, Favorite{ .action = "gone.action", .params = { { "count", 5 } } } };

    fillDefaults(favorites, registry);

    CHECK(findFavorite(favorites, "items.addEach", { { "count", 5 }, { "slot", 0 } }) == 0u);
    CHECK(findFavorite(favorites, "gone.action", { { "count", 5 } }) == 1u);
}

TEST_CASE("Favorites: one kept now goes last, and one put back with its first time goes back to its place")
{
    std::vector favorites{ stimpaks(1, "2026-12-01T10:00:00"), stimpaks(5, "2026-12-01T11:00:00"), stimpaks(10, "2026-12-01T12:00:00") };

    CHECK(keepFavorite(favorites, stimpaks(25, "2026-12-02T09:00:00")) == 3u);

    const auto removed = favorites[1];
    favorites.erase(favorites.begin() + 1);
    CHECK(keepFavorite(favorites, removed) == 1u);
    CHECK(std::get<int>(favorites[1].params.at("count")) == 5);

    // a hand edit's favorite with no time goes first; one kept at the same time as another goes after it
    CHECK(keepFavorite(favorites, stimpaks(2, "")) == 0u);
    CHECK(keepFavorite(favorites, stimpaks(3, "2026-12-01T11:00:00")) == 3u);
}

TEST_CASE("Favorites: parameters as a TOML inline table, by name, a form by its plugin and form in hex, a float with its point")
{
    CHECK(paramsText({}) == "{}");
    CHECK(paramsText({ { "item", STIMPAK }, { "count", 25 } }) == R"({ count = 25, item = { plugin = "Fallout4.esm", form = 0x023736 } })");
    CHECK(paramsText({ { "blend", true }, { "x", 100.0f }, { "y", -2.5f } }) == "{ blend = true, x = 100.0, y = -2.5 }");
    CHECK(paramsText({ { "command", std::string("say \"hi\"\\") } }) == R"({ command = "say \"hi\"\\" })");
    CHECK(paramsText({ { "a key", 1 } }) == R"({ "a key" = 1 })");
}

TEST_CASE("Favorites: by the area of their action, in the area list's order, each in the order kept, an area with none left out")
{
    const std::vector<Favorite> favorites{ { .action = "navigation.goMarker" },
        stimpaks(25, ""),
        { .action = "player.godMode" },
        { .action = "session.save" },
        { .action = "other.thing" },
        { .action = "items.addCaps" } };

    CHECK(favoriteArea("items.add") == "items");
    CHECK(favoriteArea("session.save") == "developer");
    CHECK(favoriteArea("plain") == "plain");

    const auto sections = favoriteSections(favorites);
    REQUIRE(sections.size() == 5);
    CHECK(sections[0].area == "items");
    CHECK(sections[0].favorites == std::vector<std::size_t>{ 1, 5 });
    CHECK(sections[1].area == "player");
    CHECK(sections[1].favorites == std::vector<std::size_t>{ 2 });
    CHECK(sections[2].area == "navigation");
    CHECK(sections[3].area == "developer");
    CHECK(sections[3].favorites == std::vector<std::size_t>{ 3 });
    // an area the page has no place for comes last
    CHECK(sections[4].area == "other");
    CHECK(favoriteSections({}).empty());
}
