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

TEST_CASE("SaveNames: a name a save has already gets a number, case and accents ignored")
{
    const std::vector<std::string> saves{ "Combat test", "corvega assembly plant", "Corvega Assembly Plant 2", "Caf\xC3\xA9" };

    CHECK(uniqueSaveName(saves, "Sniper test") == "Sniper test");
    CHECK(uniqueSaveName(saves, "COMBAT TEST") == "COMBAT TEST 2");
    CHECK(uniqueSaveName(saves, "Corvega Assembly Plant") == "Corvega Assembly Plant 3");
    CHECK(uniqueSaveName(saves, "Cafe") == "Cafe 2");
    CHECK(uniqueSaveName({}, "Anything") == "Anything");
}
