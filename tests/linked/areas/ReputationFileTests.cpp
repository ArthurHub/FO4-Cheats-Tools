#include <catch2/catch_test_macros.hpp>

#include "Resources.h"
#include "areas/player/ReputationFile.h"
#include "core/common/CommonUtils.h"

using namespace cheats_tools::areas::player;

TEST_CASE("ReputationFile: each [[faction]] in the file's order, with its name, section, plugin and form")
{
    const auto read = parseReputation(R"(
[[faction]]
name = "Minutemen"
section = "major"
plugin = "Fallout4.esm"
form = 0x068043

[[faction]]
name = "Mod faction"
section = "Mods"
plugin = "MyMod.esl"
form = 0x800
)");

    CHECK(read.error.empty());
    CHECK(read.skipped == 0);
    REQUIRE(read.factions.size() == 2);
    CHECK(read.factions[0].name == "Minutemen");
    CHECK(read.factions[0].section == "major");
    CHECK(read.factions[0].plugin == "Fallout4.esm");
    CHECK(read.factions[0].localId == 0x068043);
    CHECK(read.factions[1].section == "Mods");
    CHECK(read.factions[1].localId == 0x800);
}

TEST_CASE("ReputationFile: an entry missing its name, section, plugin or a form in range is left out and counted")
{
    const auto read = parseReputation(R"(
[[faction]]
name = "Good"
section = "minor"
plugin = "Fallout4.esm"
form = 0x58303

[[faction]]
section = "minor"
plugin = "Fallout4.esm"
form = 0x58303

[[faction]]
name = "No section"
plugin = "Fallout4.esm"
form = 0x58303

[[faction]]
name = "No plugin"
section = "minor"
form = 0x58303

[[faction]]
name = "Form out of range"
section = "minor"
plugin = "Fallout4.esm"
form = 0x1000000

[[faction]]
name = "Form as text"
section = "minor"
plugin = "Fallout4.esm"
form = "0x58303"
)");

    CHECK(read.skipped == 5);
    REQUIRE(read.factions.size() == 1);
    CHECK(read.factions[0].name == "Good");
}

TEST_CASE("ReputationFile: a text that is not TOML gives its error and no faction")
{
    const auto read = parseReputation("[[faction]\nname = ");
    CHECK_FALSE(read.error.empty());
    CHECK(read.factions.empty());
}

TEST_CASE("ReputationFile: the embedded defaults are TOML, Cheat Terminal's 22 factions in the shipped sections")
{
    const auto defaults = f4cf::common::getEmbeddedResourceAsStringIfExists(IDR_REPUTATION);
    REQUIRE(defaults);
    const auto read = parseReputation(*defaults);
    CHECK(read.error.empty());
    CHECK(read.skipped == 0);
    REQUIRE(read.factions.size() == 22);
    std::size_t major = 0;
    std::size_t minor = 0;
    std::size_t creatures = 0;
    for (const auto& faction : read.factions) {
        CHECK(faction.plugin == "Fallout4.esm");
        major += faction.section == "major" ? 1 : 0;
        minor += faction.section == "minor" ? 1 : 0;
        creatures += faction.section == "creatures" ? 1 : 0;
    }
    CHECK(major == 4);
    CHECK(minor == 7);
    CHECK(creatures == 11);
}
