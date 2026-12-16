#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "player/PerkChart.h"

using namespace cheats_tools;
using namespace cheats_tools::player;

namespace
{
    constexpr std::size_t STRENGTH = 0;
    constexpr std::size_t LUCK = 6;

    /**
     * A playable perk record of Fallout4.esm, its form ID also its local one.
     */
    PerkRecord record(const std::uint32_t formId, std::string name, std::optional<std::uint32_t> next = {}, std::optional<std::size_t> special = {}, const int value = 0)
    {
        return { .formId = formId,
            .plugin = "Fallout4.esm",
            .localId = formId,
            .name = std::move(name),
            .playable = true,
            .next = next,
            .special = special,
            .specialValue = value };
    }

    std::vector<std::string> names(const PerkChart& chart, const std::vector<std::size_t>& places)
    {
        std::vector<std::string> list;
        for (const auto place : places) {
            list.push_back(chart.perks()[place].name);
        }
        return list;
    }

    /**
     * Iron Fist with three ranks, Big Leagues with two, Armorer and Lucky Find with one, and a DLC's perk under no
     * SPECIAL.
     */
    std::vector<PerkRecord> records()
    {
        auto dlc = record(0x01000800, "Ammo Hog");
        dlc.plugin = "DLCNukaWorld.esm";
        dlc.localId = 0x800;
        dlc.pluginRank = 5;
        return { record(0x101, "Big Leagues", 0x102, STRENGTH, 2),
            record(0x102, "Big Leagues", {}, STRENGTH, 2),
            record(0x201, "Iron Fist", 0x202, STRENGTH, 1),
            record(0x202, "Iron Fist", 0x203, STRENGTH, 1),
            record(0x203, "Iron Fist", {}, STRENGTH, 1),
            record(0x301, "Armorer", {}, STRENGTH, 3),
            record(0x401, "Lucky Find", {}, LUCK, 1),
            dlc,
            record(0x601, "Trigger Rush") };
    }
}

TEST_CASE("PerkChart: each first rank under its SPECIAL by the value it needs, with the ranks of its chain")
{
    const PerkChart chart(records());

    CHECK(names(chart, chart.section(STRENGTH)) == std::vector<std::string>{ "Iron Fist", "Big Leagues", "Armorer" });
    CHECK(names(chart, chart.section(LUCK)) == std::vector<std::string>{ "Lucky Find" });
    const auto& ironFist = chart.perks()[chart.section(STRENGTH)[0]];
    CHECK(ironFist.ranks == std::vector<std::uint32_t>{ 0x201, 0x202, 0x203 });
    CHECK(ironFist.specialValue == 1);
    CHECK(chart.perks()[chart.section(STRENGTH)[1]].ranks.size() == 2);
}

TEST_CASE("PerkChart: a perk that needs no SPECIAL is under Other, by plugin in load order, then by name")
{
    const PerkChart chart(records());

    CHECK(names(chart, chart.section(OTHER_SECTION)) == std::vector<std::string>{ "Trigger Rush", "Ammo Hog" });
}

TEST_CASE("PerkChart: leaves out a perk not playable, hidden or with no name")
{
    auto list = records();
    list.push_back(record(0x701, "Cheat perk"));
    list.back().playable = false;
    list.push_back(record(0x702, "Hidden perk"));
    list.back().hidden = true;
    list.push_back(record(0x703, ""));
    const PerkChart chart(list);

    CHECK(chart.perks().size() == 6);
    CHECK_FALSE(chart.findPerk("Fallout4.esm", 0x701));
    CHECK_FALSE(chart.findPerk("Fallout4.esm", 0x702));
}

TEST_CASE("PerkChart: a chain that loops ends")
{
    const PerkChart chart({ record(0x801, "Loop", 0x802), record(0x802, "Loop", 0x803), record(0x803, "Loop", 0x802) });

    // 0x801 is no record's next rank, so it starts the perk; the loop of the others ends where it comes back
    REQUIRE(chart.perks().size() == 1);
    CHECK(chart.perks()[0].ranks == std::vector<std::uint32_t>{ 0x801, 0x802, 0x803 });
}

TEST_CASE("PerkChart: a perk whose last rank leads back to its first starts at its lowest level, as the game's own")
{
    std::vector<PerkRecord> list{ record(0x903, "Iron Fist", 0x901, STRENGTH, 1), record(0x901, "Iron Fist", 0x902, STRENGTH, 1), record(0x902, "Iron Fist", 0x903, STRENGTH, 1) };
    list[0].level = 18;
    list[2].level = 9;
    const PerkChart chart(list);

    REQUIRE(chart.perks().size() == 1);
    CHECK(chart.perks()[0].ranks == std::vector<std::uint32_t>{ 0x901, 0x902, 0x903 });
    CHECK(chart.perks()[0].levels == std::vector<int>{ 0, 9, 18 });
}

TEST_CASE("PerkChart: finds a perk by its first rank's form, and by name in a section or all")
{
    const PerkChart chart(records());

    REQUIRE(chart.findPerk("DLCNukaWorld.esm", 0x800));
    CHECK(chart.findPerk("DLCNukaWorld.esm", 0x800)->name == "Ammo Hog");
    CHECK_FALSE(chart.findPerk("Fallout4.esm", 0x202));
    CHECK(names(chart, chart.find({}, search::SearchQuery("lea"))) == std::vector<std::string>{ "Big Leagues" });
    CHECK(names(chart, chart.find(LUCK, search::SearchQuery("lea"))).empty());
    CHECK(chart.find(STRENGTH, search::SearchQuery()).size() == 3);
}
