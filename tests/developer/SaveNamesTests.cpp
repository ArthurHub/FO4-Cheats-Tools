#include <catch2/catch_test_macros.hpp>

#include "areas/developer/SaveNames.h"

using namespace cheats_tools::areas::developer;

TEST_CASE("SaveNames: a name loses what a file name cannot hold, and its spaces at the ends")
{
    CHECK(cleanSaveName("Combat test") == "Combat test");
    CHECK(cleanSaveName(R"( My "best": a/b\c*?<>|  )") == "My best abc");
    CHECK(cleanSaveName("tab\there") == "tabhere");
    CHECK(cleanSaveName(R"( "?" )").empty());
}

TEST_CASE("SaveNames: each '-' and '_' is a space, as the game reads the player ID after the first of them")
{
    CHECK(cleanSaveName("Before-fight_2") == "Before fight 2");
    CHECK(cleanSaveName("Raiders - wave 3") == "Raiders wave 3");
    CHECK(cleanSaveName("__test__") == "test");
    CHECK(cleanSaveName(" - _ ").empty());
}

TEST_CASE("SaveNames: a name keeps at most 40 characters, counted in UTF-8")
{
    const std::string fifty(50, 'a');
    CHECK(cleanSaveName(fifty) == std::string(40, 'a'));

    // é is two bytes and one character
    std::string accented;
    for (int i = 0; i < 45; ++i) {
        accented += "\xC3\xA9";
    }
    CHECK(cleanSaveName(accented).size() == 80);
}

TEST_CASE("SaveNames: a name whose file a save has already gets a number, case and accents ignored")
{
    const std::vector<std::string> saves{ "Combat test (_8B197FC5)",
        "corvega assembly plant (_8B197FC5)",
        "Corvega Assembly Plant 2 (_8B197FC5)",
        "Caf\xC3\xA9 (_8B197FC5)",
        "No character" };

    CHECK(uniqueSaveName(saves, "Sniper test", "8B197FC5") == "Sniper test");
    CHECK(uniqueSaveName(saves, "COMBAT TEST", "8B197FC5") == "COMBAT TEST 2");
    CHECK(uniqueSaveName(saves, "Corvega Assembly Plant", "8B197FC5") == "Corvega Assembly Plant 3");
    CHECK(uniqueSaveName(saves, "Cafe", "8B197FC5") == "Cafe 2");
    // another character's file is another file
    CHECK(uniqueSaveName(saves, "Combat test", "26BDD57B") == "Combat test");
    CHECK(uniqueSaveName(saves, "No character", "") == "No character 2");
    CHECK(uniqueSaveName({}, "Anything", "8B197FC5") == "Anything");
}
