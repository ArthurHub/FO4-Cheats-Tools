#include <catch2/catch_test_macros.hpp>

#include "Resources.h"
#include "areas/actors/CompanionsFile.h"
#include "core/common/CommonUtils.h"

using namespace cheats_tools::areas::actors;

TEST_CASE("CompanionsFile: each [[companion]] in the file's order, with its name, plugin and form")
{
    const auto read = parseCompanions(R"(
[[companion]]
name = "Piper"
plugin = "Fallout4.esm"
form = 0x002F1F

[[companion]]
name = "Mod companion"
plugin = "MyMod.esl"
form = 0x800
)");

    CHECK(read.error.empty());
    CHECK(read.skipped == 0);
    REQUIRE(read.companions.size() == 2);
    CHECK(read.companions[0].name == "Piper");
    CHECK(read.companions[0].plugin == "Fallout4.esm");
    CHECK(read.companions[0].localId == 0x002F1F);
    CHECK(read.companions[1].plugin == "MyMod.esl");
    CHECK(read.companions[1].localId == 0x800);
}

TEST_CASE("CompanionsFile: an entry missing its name, plugin or a form in range is left out and counted")
{
    const auto read = parseCompanions(R"(
[[companion]]
name = "Good"
plugin = "Fallout4.esm"
form = 0x79305

[[companion]]
plugin = "Fallout4.esm"
form = 0x79305

[[companion]]
name = "No plugin"
form = 0x79305

[[companion]]
name = "No form"
plugin = "Fallout4.esm"

[[companion]]
name = "Form out of range"
plugin = "Fallout4.esm"
form = 0x1000000

[[companion]]
name = "Form as text"
plugin = "Fallout4.esm"
form = "0x79305"
)");

    CHECK(read.skipped == 5);
    REQUIRE(read.companions.size() == 1);
    CHECK(read.companions[0].name == "Good");
}

TEST_CASE("CompanionsFile: a text that is not TOML gives its error and no companion")
{
    const auto read = parseCompanions("[[companion]\nname = ");
    CHECK_FALSE(read.error.empty());
    CHECK(read.companions.empty());
}

TEST_CASE("CompanionsFile: the embedded defaults are TOML, the 13 vanilla companions and the three of the DLC")
{
    const auto defaults = f4cf::common::getEmbeddedResourceAsStringIfExists(IDR_COMPANIONS);
    REQUIRE(defaults);
    const auto read = parseCompanions(*defaults);
    CHECK(read.error.empty());
    CHECK(read.skipped == 0);
    REQUIRE(read.companions.size() == 16);
    std::size_t vanilla = 0;
    for (const auto& companion : read.companions) {
        vanilla += companion.plugin == "Fallout4.esm" ? 1 : 0;
    }
    CHECK(vanilla == 13);
    CHECK(read.companions[13].plugin == "DLCRobot.esm");
    CHECK(read.companions[14].plugin == "DLCCoast.esm");
    CHECK(read.companions[15].plugin == "DLCNukaWorld.esm");
}
