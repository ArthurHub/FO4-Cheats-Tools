#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "navigation/MarkerList.h"

using namespace cheats_tools;
using namespace cheats_tools::navigation;

namespace
{
    constexpr std::uint32_t COMMONWEALTH = 0x3C;
    constexpr std::uint32_t FAR_HARBOR = 0x03000B0F;
    constexpr std::uint32_t UNNAMED_WORLD = 0x1234;

    MarkerRecord marker(const std::uint32_t formId, std::string name, const std::uint32_t worldspace)
    {
        return { .formId = formId, .plugin = "Fallout4.esm", .localId = formId, .name = std::move(name), .worldspace = worldspace };
    }

    /**
     * The Commonwealth and an unnamed worldspace of Fallout4.esm, Far Harbor's island of its DLC after them in the
     * load order (given first, to be sorted), and a worldspace with no markers.
     */
    std::vector<WorldspaceRecord> worldspaces()
    {
        return { { .formId = FAR_HARBOR, .plugin = "DLCCoast.esm", .localId = 0xB0F, .pluginRank = 3, .name = "Far Harbor" },
            { .formId = UNNAMED_WORLD, .plugin = "Fallout4.esm", .localId = UNNAMED_WORLD, .pluginRank = 0 },
            { .formId = COMMONWEALTH, .plugin = "Fallout4.esm", .localId = COMMONWEALTH, .pluginRank = 0, .name = "Commonwealth" },
            { .formId = 0x99, .plugin = "Fallout4.esm", .localId = 0x99, .pluginRank = 0, .name = "Empty" } };
    }

    std::vector<MarkerRecord> markers()
    {
        auto harbor = marker(0x03001000, "Far Harbor", FAR_HARBOR);
        harbor.plugin = "DLCCoast.esm";
        harbor.localId = 0x1000;
        return { marker(0x10, "Sanctuary", COMMONWEALTH),
            harbor,
            marker(0x11, "abernathy farm", COMMONWEALTH),
            marker(0x12, "", COMMONWEALTH),
            marker(0x13, "Diamond City", COMMONWEALTH),
            marker(0x14, "Test", UNNAMED_WORLD),
            marker(0x15, "Lost", 0x777) };
    }

    std::vector<std::string> names(const MarkerList& list, const std::vector<std::size_t>& places)
    {
        std::vector<std::string> found;
        for (const auto place : places) {
            found.push_back(list.markers()[place].record.name);
        }
        return found;
    }
}

TEST_CASE("The worldspaces with markers go in load order, named by plugin and form where they have no name", "[MarkerList]")
{
    const MarkerList list(worldspaces(), markers());
    REQUIRE(list.worldspaces().size() == 3);
    CHECK(list.worldspaces()[0].name == "Commonwealth");
    CHECK(list.worldspaces()[0].count == 3);
    CHECK(list.worldspaces()[1].name == "Fallout4.esm 0x1234");
    CHECK(list.worldspaces()[1].count == 1);
    CHECK(list.worldspaces()[2].name == "Far Harbor");
    CHECK(list.worldspaces()[2].id == "DLCCoast.esm:0xB0F");
}

TEST_CASE("A marker with no name is left out and counted, one of an unknown worldspace left out", "[MarkerList]")
{
    const MarkerList list(worldspaces(), markers());
    CHECK(list.unnamed() == 1);
    CHECK(list.markers().size() == 5);
}

TEST_CASE("The markers go by worldspace, then by name with no regard to case", "[MarkerList]")
{
    const MarkerList list(worldspaces(), markers());
    CHECK(names(list, list.find(std::nullopt, search::SearchQuery())) == std::vector<std::string>{ "abernathy farm", "Diamond City", "Sanctuary", "Test", "Far Harbor" });
}

TEST_CASE("Markers are found by worldspace and query", "[MarkerList]")
{
    const MarkerList list(worldspaces(), markers());
    CHECK(names(list, list.find(0, search::SearchQuery())) == std::vector<std::string>{ "abernathy farm", "Diamond City", "Sanctuary" });
    CHECK(names(list, list.find(std::nullopt, search::SearchQuery("far"))) == std::vector<std::string>{ "abernathy farm", "Far Harbor" });
    CHECK(names(list, list.find(2, search::SearchQuery("far"))) == std::vector<std::string>{ "Far Harbor" });
    CHECK(list.find(0, search::SearchQuery("harbor")).empty());
}

TEST_CASE("Four hex digits or more find a marker by its reference's form ID or its form ID within its plugin", "[MarkerList]")
{
    const MarkerList list(worldspaces(), markers());
    CHECK(names(list, list.find(std::nullopt, search::SearchQuery("0013"))) == std::vector<std::string>{ "Diamond City" });
    CHECK(names(list, list.find(std::nullopt, search::SearchQuery("03001000"))) == std::vector<std::string>{ "Far Harbor" });
    CHECK(names(list, list.find(std::nullopt, search::SearchQuery("1000"))) == std::vector<std::string>{ "Far Harbor" });
    CHECK(list.find(0, search::SearchQuery("1000")).empty());
    CHECK(list.find(std::nullopt, search::SearchQuery("13")).empty());
}

TEST_CASE("A filter keeps the markers enabled, discovered or visited, found by its id", "[MarkerList]")
{
    auto records = markers();
    records[0].shown = true;
    records[0].fastTravel = true;
    records[2].shown = true;
    records[4].disabled = true;
    const MarkerList list(worldspaces(), records);
    const search::SearchQuery all;

    CHECK(names(list, list.find(0, all, MarkerFilter::All)) == std::vector<std::string>{ "abernathy farm", "Diamond City", "Sanctuary" });
    CHECK(names(list, list.find(0, all, MarkerFilter::Enabled)) == std::vector<std::string>{ "abernathy farm", "Sanctuary" });
    CHECK(names(list, list.find(0, all, MarkerFilter::Discovered)) == std::vector<std::string>{ "abernathy farm", "Sanctuary" });
    CHECK(names(list, list.find(0, all, MarkerFilter::Visited)) == std::vector<std::string>{ "Sanctuary" });
    CHECK(markerFilterById("discovered") == MarkerFilter::Discovered);
    CHECK_FALSE(markerFilterById("hidden").has_value());
}

TEST_CASE("A worldspace is found by its id, all by none", "[MarkerList]")
{
    const MarkerList list(worldspaces(), markers());
    CHECK(list.worldspaceById("all") == std::optional<std::optional<std::size_t>>(std::optional<std::size_t>()));
    CHECK(list.worldspaceById("Fallout4.esm:0x3C") == std::optional<std::optional<std::size_t>>(std::optional<std::size_t>(0)));
    CHECK_FALSE(list.worldspaceById("Fallout4.esm:0x99").has_value());
}

TEST_CASE("A marker is found by plugin and local form ID, and keeps the flags set", "[MarkerList]")
{
    MarkerList list(worldspaces(), markers());
    const auto harbor = list.findMarker("DLCCoast.esm", 0x1000);
    REQUIRE(harbor);
    CHECK(harbor->record.name == "Far Harbor");
    CHECK_FALSE(list.findMarker("Fallout4.esm", 0x1000));

    list.setFlags(0, true, true);
    CHECK(list.markers()[0].record.shown);
    CHECK(list.markers()[0].record.fastTravel);
}

TEST_CASE("A heading turns between radians and degrees from 0 to under 360", "[MarkerList]")
{
    CHECK(headingDegrees(0.0f) == Catch::Approx(0.0f));
    CHECK(headingDegrees(3.14159265f) == Catch::Approx(180.0f));
    CHECK(headingDegrees(-1.57079633f) == Catch::Approx(270.0f));
    CHECK(headingRadians(90.0f) == Catch::Approx(1.57079633f));
    CHECK(headingRadians(-90.0f) == Catch::Approx(4.71238898f));
    CHECK(headingRadians(450.0f) == Catch::Approx(1.57079633f));
}
