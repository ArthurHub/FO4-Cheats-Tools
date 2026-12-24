#include <catch2/catch_test_macros.hpp>

#include "lists/LeveledIndex.h"

using namespace cheats_tools;
using namespace cheats_tools::lists;

namespace
{
    LeveledIndex makeIndex()
    {
        return { { "Fallout4.esm", "DLCCoast.esm", "Guns.esp" },
            { { .formId = 0x02000801, .plugin = 2, .localId = 0x801, .editorId = "LL_GunsRifle", .kind = ListKind::Items },
                { .formId = 0x0001ED2F, .plugin = 0, .localId = 0x1ED2F, .editorId = "LL_Ammo_38", .kind = ListKind::Items },
                { .formId = 0x0001E5F4, .plugin = 0, .localId = 0x1E5F4, .editorId = "LCharRaiderGun", .kind = ListKind::Npcs } } };
    }

    std::vector<std::string> names(const LeveledIndex& index, const std::vector<std::size_t>& places)
    {
        std::vector<std::string> ids;
        for (const auto place : places) {
            ids.push_back(index.lists()[place].editorId);
        }
        return ids;
    }
}

TEST_CASE("LeveledIndex: the lists by editor ID, of a plugin and a kind, only plugins with lists as sources")
{
    const auto index = makeIndex();
    CHECK(names(index, index.find({}, {}, {})) == std::vector<std::string>{ "LCharRaiderGun", "LL_Ammo_38", "LL_GunsRifle" });
    CHECK(names(index, index.find(0, {}, {})) == std::vector<std::string>{ "LCharRaiderGun", "LL_Ammo_38" });
    CHECK(names(index, index.find({}, ListKind::Items, {})) == std::vector<std::string>{ "LL_Ammo_38", "LL_GunsRifle" });
    CHECK(index.count(0, ListKind::Npcs) == 1);
    CHECK(index.count({}, {}) == 3);
    CHECK(index.sources() == std::vector<std::size_t>{ 0, 2 });
}

TEST_CASE("LeveledIndex: a query finds by the words of an editor ID and by a form ID")
{
    const auto index = makeIndex();
    CHECK(names(index, index.find({}, {}, search::SearchQuery("gun"))) == std::vector<std::string>{ "LCharRaiderGun", "LL_GunsRifle" });
    CHECK(names(index, index.find({}, {}, search::SearchQuery("rifle guns"))) == std::vector<std::string>{ "LL_GunsRifle" });
    CHECK(names(index, index.find({}, {}, search::SearchQuery("LCharRaider"))) == std::vector<std::string>{ "LCharRaiderGun" });
    CHECK(names(index, index.find({}, {}, search::SearchQuery("lchar gun"))) == std::vector<std::string>{ "LCharRaiderGun" });
    CHECK(names(index, index.find({}, {}, search::SearchQuery("0001ED2F"))) == std::vector<std::string>{ "LL_Ammo_38" });
    CHECK(index.find({}, {}, search::SearchQuery("nothing")).empty());
    CHECK(index.byForm(0x1E5F4) == 0);
    CHECK_FALSE(index.byForm(0x5));
}

TEST_CASE("LeveledIndex: entries from the lowest level, one level's in the list's order")
{
    const auto entries = byLevel({ { .name = "c", .level = 10 }, { .name = "a", .level = 1 }, { .name = "d", .level = 10 }, { .name = "b", .level = 5 } });
    std::string order;
    for (const auto& entry : entries) {
        order += entry.name;
    }
    CHECK(order == "abcd");
}

TEST_CASE("LeveledIndex: what a roll gave, the most of a thing first, the rest past the limit left to a text")
{
    CHECK(givenText({ { "Stimpak", 2 }, { ".38 Round", 24 } }, 5, "and more") == "24 .38 Round, 2 Stimpak");
    CHECK(givenText({ { "a", 1 }, { "b", 3 }, { "c", 2 } }, 2, "1 more") == "3 b, 2 c, 1 more");
    CHECK(givenText({}, 2, "more").empty());
}
