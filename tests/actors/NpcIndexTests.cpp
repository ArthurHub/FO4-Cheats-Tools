#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "actors/NpcIndex.h"

using namespace cheats_tools;
using namespace cheats_tools::actors;

namespace
{
    constexpr std::size_t FALLOUT4 = 0;
    constexpr std::size_t ROBOT = 1;
    constexpr std::size_t EMPTY_MOD = 2;
    constexpr std::size_t COAST = 3;

    NpcEntry npc(const std::size_t plugin, const std::uint32_t localId, std::string name, const NpcType type, const bool leveled = false)
    {
        return { .formId = static_cast<std::uint32_t>(plugin << 24) | localId, .plugin = plugin, .localId = localId, .name = std::move(name), .type = type, .leveled = leveled };
    }

    /**
     * Fallout4.esm's raiders (three records of one name, the leveled one last in load order), a ghoul raider of the same
     * name, a settler and a deathclaw; Automatron's robot; Far Harbor's angler; and a plugin with no NPCs.
     */
    NpcIndex index(const std::vector<CommonGroupDef>& groups = {})
    {
        return NpcIndex({ "Fallout4.esm", "DLCRobot.esm", "EmptyMod.esp", "DLCCoast.esm" },
            { npc(FALLOUT4, 0x300, "Raider", NpcType::Humans, true),
                npc(FALLOUT4, 0x100, "Raider", NpcType::Humans),
                npc(FALLOUT4, 0x200, "Raider", NpcType::Humans),
                npc(FALLOUT4, 0x400, "raider", NpcType::Ghouls),
                npc(FALLOUT4, 0x500, "Settler", NpcType::Humans),
                npc(FALLOUT4, 0x600, "Deathclaw", NpcType::Creatures),
                npc(ROBOT, 0x800, "Rust Devil Robot", NpcType::Robots, true),
                npc(COAST, 0x900, "Angler", NpcType::Creatures) },
            groups);
    }

    std::vector<std::string> names(const NpcIndex& index, const std::vector<std::size_t>& places)
    {
        std::vector<std::string> found;
        for (const auto place : places) {
            found.push_back(index.entries()[place].name);
        }
        return found;
    }
}

TEST_CASE("NpcIndex: the sources are Common NPCs, All plugins, then each plugin with NPCs in load order")
{
    const auto npcs = index();
    REQUIRE(npcs.sources().size() == 5);
    CHECK(npcs.sourceId(0) == "common");
    CHECK(npcs.sourceId(1) == "all");
    CHECK(npcs.sourceId(2) == "Fallout4.esm");
    CHECK(npcs.sourceId(3) == "DLCRobot.esm");
    CHECK(npcs.sourceId(4) == "DLCCoast.esm");
    CHECK(npcs.sourceById("dlccoast.esm") == 4u);
    CHECK_FALSE(npcs.sourceById("EmptyMod.esp").has_value());
}

TEST_CASE("NpcIndex: one NPC of each name, the leveled one first, the same name across case")
{
    auto npcs = index();
    const auto all = *npcs.sourceById("all");
    const auto found = npcs.find(all, std::nullopt, search::SearchQuery());
    CHECK(names(npcs, found) == std::vector<std::string>{ "Angler", "Deathclaw", "Raider", "Rust Devil Robot", "Settler" });
    const auto raider = found[2];
    CHECK(npcs.entries()[raider].leveled);
    CHECK(npcs.entries()[raider].localId == 0x300);
    CHECK(npcs.isFirstOfName(raider));
    CHECK(npcs.sameNameCount(raider) == 4);
    CHECK(npcs.count(all, std::nullopt) == 5);
}

TEST_CASE("NpcIndex: a type keeps the first of a name among its own")
{
    const auto npcs = index();
    const auto all = *npcs.sourceById("all");
    const auto ghouls = npcs.find(all, NpcType::Ghouls, search::SearchQuery());
    REQUIRE(ghouls.size() == 1);
    CHECK(npcs.entries()[ghouls[0]].localId == 0x400);
    CHECK_FALSE(npcs.isFirstOfName(ghouls[0]));
    CHECK(npcs.count(all, NpcType::Humans) == 2);
    CHECK(npcs.count(all, NpcType::Synths) == 0);
}

TEST_CASE("NpcIndex: every record while the option is off, in name then load order")
{
    auto npcs = index();
    const auto revision = npcs.revision();
    npcs.setOptions({ .oneOfEachName = false });
    CHECK(npcs.revision() == revision + 1);
    npcs.setOptions({ .oneOfEachName = false });
    CHECK(npcs.revision() == revision + 1);
    const auto fallout4 = *npcs.sourceById("Fallout4.esm");
    const auto raiders = npcs.find(fallout4, std::nullopt, search::SearchQuery("raider"));
    REQUIRE(raiders.size() == 4);
    CHECK(npcs.entries()[raiders[0]].localId == 0x300);
    CHECK(npcs.entries()[raiders[1]].localId == 0x100);
    CHECK(npcs.entries()[raiders[2]].localId == 0x200);
    CHECK(npcs.count(fallout4, std::nullopt) == 6);
}

TEST_CASE("NpcIndex: a plugin lists its own NPCs, and a query matches the start of a word")
{
    const auto npcs = index();
    const auto robot = *npcs.sourceById("DLCRobot.esm");
    CHECK(names(npcs, npcs.find(robot, std::nullopt, search::SearchQuery())) == std::vector<std::string>{ "Rust Devil Robot" });
    const auto all = *npcs.sourceById("all");
    CHECK(names(npcs, npcs.find(all, std::nullopt, search::SearchQuery("dev"))) == std::vector<std::string>{ "Rust Devil Robot" });
    CHECK(npcs.find(all, std::nullopt, search::SearchQuery("evil")).empty());
}

TEST_CASE("NpcIndex: four hex digits or more find the very record by its form ID or its form ID within its plugin")
{
    const auto npcs = index({ { .name = "Creatures", .npcs = { { "Fallout4.esm", 0x600 }, { "DLCCoast.esm", 0x900 } } } });
    const auto all = *npcs.sourceById("all");
    const auto find = [&](const std::size_t source, const std::string& query) {
        return npcs.find(source, std::nullopt, search::SearchQuery(query));
    };

    // a record that is not the first of its name is found itself, with one NPC of each name too
    const auto raider = find(all, "0200");
    REQUIRE(raider.size() == 1);
    CHECK(npcs.entries()[raider[0]].localId == 0x200);
    CHECK(names(npcs, find(all, "03000900")) == std::vector<std::string>{ "Angler" });
    CHECK(names(npcs, find(all, "0900")) == std::vector<std::string>{ "Angler" });
    CHECK(names(npcs, find(*npcs.sourceById("DLCRobot.esm"), "01000800")) == std::vector<std::string>{ "Rust Devil Robot" });
    CHECK(find(*npcs.sourceById("DLCRobot.esm"), "0900").empty());
    CHECK(find(all, "900").empty());

    const auto common = npcs.findCommon(std::nullopt, search::SearchQuery("0900"));
    CHECK(names(npcs, common[0]) == std::vector<std::string>{ "Angler" });
    CHECK(names(npcs, find(*npcs.sourceById("common"), "0600")) == std::vector<std::string>{ "Deathclaw" });
}

TEST_CASE("NpcIndex: Common NPCs are the file's groups, an NPC the load order lacks left out and counted")
{
    const std::vector<CommonGroupDef> groups{
        { .name = "Raiders", .npcs = { { "Fallout4.esm", 0x100 }, { "fallout4.esm", 0x200 }, { "Fallout4.esm", 0x999 } } },
        { .name = "Nuka-World", .npcs = { { "DLCNukaWorld.esm", 0x10 } } },
        { .name = "Creatures", .npcs = { { "Fallout4.esm", 0x600 }, { "DLCCoast.esm", 0x900 }, { "Fallout4.esm", 0x100 } } },
    };
    const auto npcs = index(groups);
    REQUIRE(npcs.commonGroups().size() == 2);
    CHECK(npcs.commonGroups()[0].name == "Raiders");
    CHECK(npcs.commonGroups()[1].name == "Creatures");
    CHECK(npcs.commonMissing() == 2);

    // every record a group names, the same name twice too, in the file's order; a record in two groups once in the source
    const auto common = *npcs.sourceById("common");
    const auto inGroups = npcs.findCommon(std::nullopt, search::SearchQuery());
    CHECK(names(npcs, inGroups[0]) == std::vector<std::string>{ "Raider", "Raider" });
    CHECK(names(npcs, inGroups[1]) == std::vector<std::string>{ "Deathclaw", "Angler", "Raider" });
    CHECK(npcs.count(common, std::nullopt) == 4);

    // a type narrows the groups
    const auto creatures = npcs.findCommon(NpcType::Creatures, search::SearchQuery());
    CHECK(creatures[0].empty());
    CHECK(names(npcs, creatures[1]) == std::vector<std::string>{ "Deathclaw", "Angler" });
    CHECK(npcs.count(common, NpcType::Creatures) == 2);
}

TEST_CASE("NpcIndex: a record by its plugin and form, and a type by its id")
{
    const auto npcs = index();
    const auto found = npcs.findForm("DLCCOAST.ESM", 0x900);
    REQUIRE(found.has_value());
    CHECK(npcs.entries()[*found].name == "Angler");
    CHECK_FALSE(npcs.findForm("DLCCoast.esm", 0x901).has_value());
    CHECK(npcTypeById("superMutants") == NpcType::SuperMutants);
    CHECK_FALSE(npcTypeById("all").has_value());
}

TEST_CASE("NpcIndex: an empty index, of a game not read, has no source and finds nothing")
{
    const NpcIndex npcs;
    CHECK(npcs.sources().empty());
    CHECK(npcs.find(0, std::nullopt, search::SearchQuery()).empty());
    CHECK(npcs.count(1, std::nullopt) == 0);
}
