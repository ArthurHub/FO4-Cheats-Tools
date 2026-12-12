#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>

#include "Resources.h"
#include "areas/actors/VendorsFile.h"
#include "core/common/CommonUtils.h"

using namespace cheats_tools::areas::actors;

TEST_CASE("VendorsFile: each [[vendor]] in the file's order, with its name, section, what it sells, its form and its place")
{
    const auto read = parseVendors(R"(
[[vendor]]
name = "Arturo Rodriguez"
section = "Diamond City"
sells = "Weapons, armor and ammo"
plugin = "Fallout4.esm"
form = 0x002CB9
place = { plugin = "Fallout4.esm", form = 0x001E55 }
x = 1030.8
y = -224.2
z = 64

[[vendor]]
name = "Mod vendor"
section = "Mods"
plugin = "MyMod.esl"
form = 0x800
)");

    CHECK(read.error.empty());
    CHECK(read.skipped == 0);
    REQUIRE(read.vendors.size() == 2);
    const auto& arturo = read.vendors[0];
    CHECK(arturo.name == "Arturo Rodriguez");
    CHECK(arturo.section == "Diamond City");
    CHECK(arturo.sells == "Weapons, armor and ammo");
    CHECK(arturo.localId == 0x002CB9);
    REQUIRE(arturo.place);
    CHECK(arturo.place->plugin == "Fallout4.esm");
    CHECK(arturo.place->localId == 0x001E55);
    CHECK(arturo.place->y < -224.0f);
    // a whole number is a position too
    CHECK(arturo.place->z > 63.9f);
    CHECK(read.vendors[1].sells.empty());
    CHECK_FALSE(read.vendors[1].place);
}

TEST_CASE("VendorsFile: an entry missing its name, section, plugin or a form in range is left out, a place not whole is none")
{
    const auto read = parseVendors(R"(
[[vendor]]
name = "No position"
section = "Diamond City"
plugin = "Fallout4.esm"
form = 0x2CC0
place = { plugin = "Fallout4.esm", form = 0x1E56 }

[[vendor]]
section = "Diamond City"
plugin = "Fallout4.esm"
form = 0x2CC0

[[vendor]]
name = "No section"
plugin = "Fallout4.esm"
form = 0x2CC0

[[vendor]]
name = "Form out of range"
section = "Diamond City"
plugin = "Fallout4.esm"
form = 0x1000000
)");

    CHECK(read.skipped == 3);
    REQUIRE(read.vendors.size() == 1);
    CHECK(read.vendors[0].name == "No position");
    CHECK_FALSE(read.vendors[0].place);
}

TEST_CASE("VendorsFile: the embedded defaults are TOML, every vendor with a place, the sections in the design's order")
{
    const auto defaults = f4cf::common::getEmbeddedResourceAsStringIfExists(IDR_VENDORS);
    REQUIRE(defaults);
    const auto read = parseVendors(*defaults);
    CHECK(read.error.empty());
    CHECK(read.skipped == 0);
    CHECK(read.vendors.size() == 68);
    std::vector<std::string> sections;
    std::set<std::string> names;
    for (const auto& vendor : read.vendors) {
        CHECK(vendor.place);
        CHECK_FALSE(vendor.sells.empty());
        CHECK(names.insert(vendor.name).second);
        if (sections.empty() || sections.back() != vendor.section) {
            sections.push_back(vendor.section);
        }
    }
    CHECK(sections ==
          std::vector<std::string>{ "Diamond City", "Goodneighbor", "Bunker Hill", "Vault 81", "Traveling", "Factions", "Settlements", "Far Harbor", "Automatron", "Nuka-World" });
    // the vendors who wait in a holding cell until their shop is built are not listed, Doctor Sun is
    CHECK_FALSE(names.contains("Smiling Larry"));
    CHECK(names.contains("Doctor Sun"));
}
