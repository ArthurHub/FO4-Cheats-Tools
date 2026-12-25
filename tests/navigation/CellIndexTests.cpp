#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <string>
#include <vector>

#include "navigation/CellIndex.h"

using namespace cheats_tools::navigation;
using cheats_tools::search::SearchQuery;

namespace
{
    const std::vector<std::string> PLUGINS{ "Fallout4.esm", "Empty.esp", "Home.esp" };

    Cell interior(const std::size_t plugin, const std::uint32_t localId, std::string name, std::string editorId)
    {
        return { .formId = static_cast<std::uint32_t>(plugin << 24) | localId, .plugin = plugin, .localId = localId, .name = std::move(name), .editorId = std::move(editorId) };
    }

    Cell exterior(const std::uint32_t localId, std::string editorId, const Square square)
    {
        return { .formId = localId, .localId = localId, .editorId = std::move(editorId), .kind = CellKind::Exterior, .square = square };
    }

    CellIndex sample()
    {
        return { PLUGINS,
            { interior(0, 0x1F7A9, "", "QASmoke"),
                interior(0, 0x2A728, "Vault 81", "Vault81"),
                interior(2, 0x800, "Lakeside Cabin", "HomeCabinInterior"),
                exterior(0xDB45, "PoseidonEnergyTurbineExt", { 2, 7 }) },
            { { .plugin = "Fallout4.esm", .localId = 0x3C, .editorId = "Commonwealth", .name = "Commonwealth", .squares = { { -3, 2 }, { 0, 0 }, { 2, 7 } } } } };
    }

    std::vector<std::string> shown(const CellIndex& index, const std::vector<std::size_t>& places)
    {
        std::vector<std::string> names;
        for (const auto place : places) {
            names.push_back(index.cells()[place].shown());
        }
        return names;
    }

    FileCell fileCell(const std::uint32_t localId, std::string editorId, const std::int32_t x, const std::int32_t y, const std::uint32_t world = 0x3C)
    {
        return { .cell = { .plugin = "Fallout4.esm", .localId = localId },
            .editorId = std::move(editorId),
            .world = { .plugin = "Fallout4.esm", .localId = world },
            .x = x,
            .y = y };
    }
}

TEST_CASE("CellIndex: the cells by the name each is listed by, its own or its editor ID")
{
    const auto index = sample();

    CHECK(shown(index, index.find(std::nullopt, std::nullopt, {})) == std::vector<std::string>{ "Lakeside Cabin", "PoseidonEnergyTurbineExt", "QASmoke", "Vault 81" });
    CHECK(shown(index, index.find(0, CellKind::Interior, {})) == std::vector<std::string>{ "QASmoke", "Vault 81" });
    CHECK(index.count(std::nullopt, CellKind::Interior) == 3);
    CHECK(index.count(2, CellKind::Exterior) == 0);
    CHECK(index.sources() == std::vector<std::size_t>{ 0, 2 });
}

TEST_CASE("CellIndex: a cell with neither a name nor an editor ID is after the others, by its form ID")
{
    auto nameless = interior(0, 0x198D87, "", "00198D87");
    nameless.nameless = true;
    const CellIndex index(PLUGINS, { nameless, interior(0, 0x1F7A9, "", "QASmoke"), interior(0, 0x2A728, "Vault 81", "Vault81") }, {});

    CHECK(shown(index, index.find(std::nullopt, std::nullopt, {})) == std::vector<std::string>{ "QASmoke", "Vault 81", "00198D87" });
    CHECK(shown(index, index.find(std::nullopt, std::nullopt, SearchQuery("00198D87"))) == std::vector<std::string>{ "00198D87" });
}

TEST_CASE("CellIndex: a search finds a cell by its name, its editor ID or its form ID")
{
    const auto index = sample();
    const auto found = [&](const char* query) {
        return shown(index, index.find(std::nullopt, std::nullopt, SearchQuery(query)));
    };

    CHECK(found("cabin") == std::vector<std::string>{ "Lakeside Cabin" });
    CHECK(found("home interior") == std::vector<std::string>{ "Lakeside Cabin" });
    CHECK(found("poseidon ext") == std::vector<std::string>{ "PoseidonEnergyTurbineExt" });
    CHECK(found("02000800") == std::vector<std::string>{ "Lakeside Cabin" });
    CHECK(found("0001F7A9") == std::vector<std::string>{ "QASmoke" });
    CHECK(found("nowhere").empty());
}

TEST_CASE("CellIndex: a cell by its form, an exterior by its square, and a worldspace by its form")
{
    const auto index = sample();

    REQUIRE(index.byForm("Home.esp", 0x800));
    CHECK(index.byForm("Home.esp", 0x800)->editorId == "HomeCabinInterior");
    CHECK_FALSE(index.byForm("Fallout4.esm", 0x800));
    const auto world = index.worldByForm("Fallout4.esm", 0x3C);
    REQUIRE(world);
    CHECK_FALSE(index.worldByForm("Home.esp", 0x3C));
    REQUIRE(index.at(*world, { 2, 7 }));
    CHECK(index.at(*world, { 2, 7 })->editorId == "PoseidonEnergyTurbineExt");
    // a cell with no editor ID is there, and has no row
    CHECK_FALSE(index.at(*world, { 0, 0 }));
    CHECK(index.worlds()[*world].has({ 0, 0 }));
    CHECK_FALSE(index.worlds()[*world].has({ 1, 1 }));
    const auto [least, most] = boundsOf(index.worlds()[*world]);
    CHECK(least == Square{ -3, 0 });
    CHECK(most == Square{ 2, 7 });
}

TEST_CASE("CellIndex: the files' exteriors put together, a cell named by the last plugin that names it, a square once")
{
    const auto merged = mergeExteriors({ { fileCell(0x10, "SanctuaryExt", -20, 22), fileCell(0x11, "", 0, 0), fileCell(0x20, "DiamondCityExt", 0, 0, 0x50) },
        { fileCell(0x10, "", -20, 22), fileCell(0x11, "ModCampExt", 0, 0) },
        { fileCell(0x10, "SanctuaryNewExt", -20, 22), fileCell(0x12, "", 1, 0) } });

    REQUIRE(merged.named.size() == 3);
    CHECK(merged.named[0].editorId == "SanctuaryNewExt");
    CHECK(merged.named[1].editorId == "DiamondCityExt");
    CHECK(merged.named[2].editorId == "ModCampExt");
    REQUIRE(merged.worlds.size() == 2);
    CHECK(merged.worlds[0].localId == 0x3C);
    CHECK(merged.worlds[0].squares == std::vector<Square>{ { -20, 22 }, { 0, 0 }, { 1, 0 } });
    CHECK(merged.worlds[1].squares == std::vector<Square>{ { 0, 0 } });
}
