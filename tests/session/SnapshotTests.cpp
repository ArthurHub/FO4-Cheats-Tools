#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "session/Snapshot.h"

using namespace cheats_tools::session;
using f4cf::game::Plugin;

TEST_CASE("Snapshot: the text has each section's lines under its title, or what it says for none")
{
    CHECK(snapshotText("Cheats and Tools 1.0", { { .title = "Game", .lines = { "Fallout 4", "F4SE" } }, { .title = "Target", .none = "nothing picked" } }) ==
          "Cheats and Tools 1.0\r\n\r\nGame\r\n  Fallout 4\r\n  F4SE\r\n\r\nTarget\r\n  nothing picked\r\n");
    CHECK(snapshotFileName({ .year = 2026, .month = 12, .day = 4, .hour = 7, .minute = 5, .second = 9 }) == "Snapshot 2026-12-04 07.05.09.txt");
}

TEST_CASE("Snapshot: the load order by form ID index, the plugins without a master named, and those not loaded")
{
    const std::vector<Plugin> plugins{ { .name = "Fallout4.esm", .loaded = true },
        { .name = "Light.esl", .loaded = true, .light = true, .index = 2 },
        { .name = "Patch.esp", .loaded = true, .index = 0x1F, .missingMasters = { "DLCCoast.esm", "Gone.esm" } },
        { .name = "Off.esp", .missingMasters = { "Gone.esm" } } };
    const auto sections = pluginSections(plugins);

    REQUIRE(sections.size() == 3);
    CHECK(sections[0].lines == std::vector<std::string>{ "1F Patch.esp - MISSING ITS MASTER DLCCoast.esm, Gone.esm" });
    CHECK(sections[1].title == "Load order: 3 plugins, 1 of them light");
    CHECK(sections[1].lines == std::vector<std::string>{ "00 Fallout4.esm", "FE 002 Light.esl", "1F Patch.esp - MISSING ITS MASTER DLCCoast.esm, Gone.esm" });
    CHECK(sections[2].lines == std::vector<std::string>{ "Off.esp - MISSING ITS MASTER Gone.esm" });
    CHECK(pluginsMissingMasters(plugins) == 1);
}
