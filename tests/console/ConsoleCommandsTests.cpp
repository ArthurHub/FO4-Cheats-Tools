#include <catch2/catch_test_macros.hpp>

#include "areas/developer/console/ConsoleCommands.h"

using namespace cheats_tools::areas::developer::console;

TEST_CASE("ConsoleCommands: a command is its lines, trimmed, the blank ones left out")
{
    CHECK(commandLines("tgm") == std::vector<std::string>{ "tgm" });
    CHECK(commandLines("  tgm \r\n\n\ttcl\n") == std::vector<std::string>{ "tgm", "tcl" });
    CHECK(commandLines(" \n \t ").empty());
    CHECK(commandLines("").empty());
}

TEST_CASE("ConsoleCommands: the game's error lines, as Fallout 4 VR prints them, any case")
{
    for (const auto* line : { "Item 'healht' not found for parameter Actor Value.",
             "Compiled script not saved!",
             "Script command \"xyzzy\" not found.",
             "Missing parameter ObjectID.",
             "Axis (X,Y,Z) required for parameter Axis.",
             "Invalid weather '0000000f' for parameter Weather ID.",
             "GameSetting fNoSuchSetting >> NOT FOUND",
             "Script game does not contain a global function NoSuchFunction ",
             "Unknown command",
             "An error happened" }) {
        INFO(line);
        CHECK(isErrorLine(line));
    }
    for (const auto* line : { "God Mode ON", "Caps added to player (1000)", "GetItemCount >> 0.00", "Collision -> Off", "" }) {
        INFO(line);
        CHECK_FALSE(isErrorLine(line));
    }
}
