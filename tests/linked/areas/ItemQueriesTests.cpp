#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <string>
#include <vector>

#include "areas/items/ItemQueries.h"

using namespace cheats_tools;
using areas::items::itemsQuery;
using json = nlohmann::json;

namespace
{
    /**
     * Two items of Fallout4.esm, read only once a game is "loaded", the player having three of the Stimpak.
     */
    struct ItemsSetup
    {
        items::ItemIndex index{ { { .name = "Fallout4.esm" } },
            { { .id = "aid.chems", .type = items::ItemType::Aid } },
            { { .formId = 0x00023736, .plugin = 0, .type = items::ItemType::Aid, .groups = 1, .name = "Stimpak" },
                { .formId = 0x0004F46A, .plugin = 0, .type = items::ItemType::Weapon, .name = "Laser Gun" } } };
        bool loaded = true;
        areas::items::ItemQueriesHost host{ .index =
                                                [this] {
                                                    return loaded ? &index : nullptr;
                                                },
            .inventoryCount =
                [](const std::uint32_t formId) {
                    return formId == 0x00023736 ? 3 : 0;
                },
            .keywords =
                [](std::uint32_t) {
                    return std::vector<std::string>{ "ObjectTypeStimpak" };
                } };
    };
}

TEST_CASE("ItemQueries: items lists the items of a source and a type that match a query")
{
    ItemsSetup setup;

    const auto all = itemsQuery(setup.host, json::object());
    CHECK(all["total"] == 2);
    REQUIRE(all["items"].size() == 2);
    CHECK(all["items"][0]["name"] == "Laser Gun");
    CHECK(
        all["items"][1] == json{ { "name", "Stimpak" }, { "plugin", "Fallout4.esm" }, { "localId", "0x23736" }, { "type", "aid" }, { "groups", { "aid.chems" } }, { "have", 3 } });

    const auto chems = itemsQuery(setup.host, { { "type", "aid.chems" }, { "source", "fallout4.esm" }, { "keywords", true } });
    REQUIRE(chems["items"].size() == 1);
    CHECK(chems["items"][0]["keywords"] == json{ "ObjectTypeStimpak" });
    CHECK(itemsQuery(setup.host, { { "query", "las" } })["items"][0]["name"] == "Laser Gun");
    CHECK(itemsQuery(setup.host, { { "limit", 1 } })["items"].size() == 1);
    CHECK(itemsQuery(setup.host, { { "limit", 1 } })["total"] == 2);
}

TEST_CASE("ItemQueries: items refuses an unknown source, type or limit, and items before a game is loaded")
{
    ItemsSetup setup;

    CHECK_THROWS_AS(itemsQuery(setup.host, { { "source", "Other.esp" } }), std::invalid_argument);
    CHECK_THROWS_AS(itemsQuery(setup.host, { { "type", "weapons.energy" } }), std::invalid_argument);
    CHECK_THROWS_AS(itemsQuery(setup.host, { { "limit", 0 } }), std::invalid_argument);
    setup.loaded = false;
    CHECK(itemsQuery(setup.host, json::object())["loaded"] == false);
}
