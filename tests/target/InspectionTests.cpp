#include <catch2/catch_test_macros.hpp>

#include <numbers>

#include "target/Inspection.h"

using namespace cheats_tools::target;

TEST_CASE("Inspection: a position has one decimal and a space between thousands")
{
    CHECK(positionText(-11482.0f, 3917.44f, 1422.75f) == "-11 482.0, 3 917.4, 1 422.8");
    CHECK(positionText(0.0f, -0.01f, 999.9f) == "0.0, 0.0, 999.9");
    CHECK(positionText(1000.0f, -123456.0f, -1234568.0f) == "1 000.0, -123 456.0, -1 234 568.0");
}

TEST_CASE("Inspection: a rotation is in degrees from 0 to 360")
{
    constexpr auto pi = std::numbers::pi_v<float>;
    CHECK(rotationText(0.0f, pi, -pi / 2.0f) == "0.0\u00B0, 180.0\u00B0, 270.0\u00B0");
    // a whole turn, and what rounds to one, is none
    CHECK(rotationText(2.0f * pi, -0.0001f, 5.0f * pi) == "0.0\u00B0, 0.0\u00B0, 180.0\u00B0");
    // a negative zero has no sign
    CHECK(rotationText(-0.0f, -2.0f * pi, 0.0f) == "0.0\u00B0, 0.0\u00B0, 0.0\u00B0");
}

TEST_CASE("Inspection: a form ID is eight hex digits")
{
    CHECK(hexId(0x1E5F4) == "0001E5F4");
    CHECK(hexId(0xFF001B2E) == "FF001B2E");
}

TEST_CASE("Inspection: the plugins that change a record are its files but the one that defines it")
{
    const auto chain = pluginChain("Fallout4.esm", { "Fallout4.esm", "DLCCoast.esm", "Patch.esp" });
    CHECK(chain.definedBy == "Fallout4.esm");
    CHECK(chain.changedBy == std::vector<std::string>{ "DLCCoast.esm", "Patch.esp" });
    CHECK(joined(chain.changedBy) == "DLCCoast.esm, Patch.esp");

    // a placed reference's files may lack the plugin that defines it
    CHECK(pluginChain("Fallout4.esm", { "Patch.esp" }).changedBy == std::vector<std::string>{ "Patch.esp" });
    CHECK(pluginChain("", {}).changedBy.empty());
}
