#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <string>
#include <vector>

#include "areas/items/ModQueries.h"

using namespace cheats_tools;
using areas::items::modsQuery;
using areas::items::ModStack;
using json = nlohmann::json;

namespace
{
    constexpr std::uint32_t RECEIVER = 0x100;
    constexpr std::uint32_t BARREL = 0x101;
    constexpr std::uint32_t MUZZLE = 0x102;
    constexpr std::uint32_t LEGENDARY = 0x103;
    constexpr std::uint32_t MA_RIFLE = 0x200;
    constexpr std::uint32_t RIFLE = 0x000DF42E;

    /**
     * A rifle's receiver, barrels (the long one opening the muzzle), a suppressor and a legendary effect; the player
     * holding a rifle with the long barrel, and carrying another rifle and a 10mm pistol, until the test empties the
     * inventory. The mods are read only once a game is "loaded".
     */
    struct ModsSetup
    {
        items::ModIndex index{ { { .name = "Fallout4.esm" } },
            { { .formId = RECEIVER, .editorId = "ap_gun_Receiver", .name = "Receiver" },
                { .formId = BARREL, .editorId = "ap_gun_Barrel" },
                { .formId = MUZZLE, .editorId = "ap_gun_Muzzle", .name = "Muzzle" },
                { .formId = LEGENDARY, .editorId = "ap_Legendary" },
                { .formId = MA_RIFLE, .editorId = "ma_CombatRifle" } },
            { { .formId = 0x1001, .name = "Standard Receiver", .attachPoint = RECEIVER, .targetKeywords = { MA_RIFLE } },
                { .formId = 0x1004, .name = "Short Barrel", .attachPoint = BARREL, .targetKeywords = { MA_RIFLE } },
                { .formId = 0x1005, .name = "Long Barrel", .attachPoint = BARREL, .attachParents = { MUZZLE }, .targetKeywords = { MA_RIFLE }, .looseItem = 0x5005 },
                { .formId = 0x1006, .name = "Suppressor", .attachPoint = MUZZLE, .targetKeywords = { MA_RIFLE } },
                { .formId = 0x1007, .name = "Instigating", .attachPoint = LEGENDARY } } };
        bool loaded = true;
        std::vector<ModStack> stacks{
            { .formId = RIFLE,
                .plugin = "Fallout4.esm",
                .localId = RIFLE,
                .stack = 1,
                .name = "Long Combat Rifle",
                .equipped = true,
                .target = { .kind = items::ItemType::Weapon, .slots = { RECEIVER, BARREL, LEGENDARY }, .keywords = { MA_RIFLE }, .attached = { 0x1001, 0x1005 } },
                .instance = { { .formId = 0x1001 }, { .formId = 0x1005, .index = 1 } } },
            { .formId = RIFLE,
                .plugin = "Fallout4.esm",
                .localId = RIFLE,
                .stack = 0,
                .name = "Combat Rifle",
                .target = { .kind = items::ItemType::Weapon, .slots = { RECEIVER, BARREL, LEGENDARY }, .keywords = { MA_RIFLE } } },
            { .formId = 0x0004822B,
                .plugin = "Fallout4.esm",
                .localId = 0x4822B,
                .name = "10mm Pistol",
                .target = { .kind = items::ItemType::Weapon, .slots = { RECEIVER } },
                .deadMods = 2 },
        };
        areas::items::ModQueriesHost host{ .index =
                                               [this] {
                                                   return loaded ? &index : nullptr;
                                               },
            .stacks =
                [this] {
                    return stacks;
                },
            .keywordId =
                [](std::uint32_t) {
                    return std::string("WeaponTypeRifle");
                } };
    };
}

TEST_CASE("ModQueries: mods lists the mods that fit the held weapon by slot, Legendary first")
{
    ModsSetup setup;

    const auto held = modsQuery(setup.host, json::object());

    CHECK(held["item"]["name"] == "Long Combat Rifle");
    CHECK(held["item"]["held"] == true);
    CHECK(held["item"]["stack"] == 1);
    CHECK(held["total"] == 5);
    REQUIRE(held["slots"].size() == 4);
    CHECK(held["slots"][0]["name"] == "Legendary");
    CHECK(held["slots"][1]["name"] == "Receiver");
    CHECK(held["slots"][2]["name"] == "Barrel");
    CHECK(held["slots"][3]["name"] == "Muzzle");
    CHECK(held["slots"][2]["attached"] == json{ { "name", "Long Barrel" }, { "form", "00001005" } });
    const auto& longBarrel = held["slots"][2]["mods"][0];
    CHECK(longBarrel["name"] == "Long Barrel");
    CHECK(longBarrel["localId"] == "0x1005");
    CHECK(longBarrel["attachPoint"] == "ap_gun_Barrel");
    CHECK(longBarrel["opens"] == json{ "ap_gun_Muzzle" });
    CHECK(longBarrel["targetKeywords"] == json{ "ma_CombatRifle" });
    CHECK(longBarrel["looseItem"] == "00005005");
    CHECK(longBarrel["attached"] == true);
    CHECK(longBarrel["fits"] == true);
    CHECK(held["slots"][0]["mods"][0]["legendary"] == true);
    CHECK_FALSE(held.contains("raw"));
}

TEST_CASE("ModQueries: mods answers for an item and a stack, a query, and raw")
{
    ModsSetup setup;

    const auto other = modsQuery(setup.host, { { "form", "000DF42E" }, { "stack", 0 } });
    CHECK(other["item"]["name"] == "Combat Rifle");
    CHECK(other["slots"].size() == 3);

    CHECK(modsQuery(setup.host, { { "form", "000DF42E" } })["item"]["stack"] == 1);
    CHECK(modsQuery(setup.host, { { "query", "short" } })["total"] == 1);

    const auto raw = modsQuery(setup.host, { { "raw", true } })["raw"];
    CHECK(raw["recordSlots"] == json{ "ap_gun_Receiver", "ap_gun_Barrel", "ap_Legendary" });
    CHECK(raw["openSlots"] == json{ "ap_gun_Receiver", "ap_gun_Barrel", "ap_Legendary", "ap_gun_Muzzle" });
    CHECK(raw["keywords"] == json{ "WeaponTypeRifle" });
    REQUIRE(raw["instance"].size() == 2);
    CHECK(
        raw["instance"][1] == json{ { "form", "00001005" }, { "name", "Long Barrel" }, { "attachPoint", "ap_gun_Barrel" }, { "index", 1 }, { "rank", 0 }, { "disabled", false } });
}

TEST_CASE("ModQueries: mods with items lists the player's weapon and armor stacks")
{
    ModsSetup setup;

    const auto items = modsQuery(setup.host, { { "items", true } })["items"];

    REQUIRE(items.size() == 3);
    CHECK(items[0]["name"] == "Long Combat Rifle");
    CHECK(items[0]["mods"] == json{ { { "name", "Standard Receiver" }, { "form", "00001001" } }, { { "name", "Long Barrel" }, { "form", "00001005" } } });
    CHECK(items[0]["legendary"] == nullptr);
    CHECK(items[2]["kind"] == "weapons");
    CHECK(items[2]["held"] == false);
    CHECK(items[0]["deadMods"] == 0);
    CHECK(items[2]["deadMods"] == 2);
}

TEST_CASE("ModQueries: mods refuses an item not carried, nothing held, and mods before a game is loaded")
{
    ModsSetup setup;

    CHECK_THROWS_AS(modsQuery(setup.host, { { "form", "000DF42E" }, { "stack", 5 } }), std::invalid_argument);
    CHECK_THROWS_AS(modsQuery(setup.host, { { "form", "00000001" } }), std::invalid_argument);
    setup.stacks.erase(setup.stacks.begin());
    CHECK_THROWS_AS(modsQuery(setup.host, json::object()), std::invalid_argument);
    setup.loaded = false;
    CHECK(modsQuery(setup.host, json::object())["loaded"] == false);
}
