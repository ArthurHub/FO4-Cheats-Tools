#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "areas/developer/console/CommandTable.h"

using cheats_tools::areas::developer::console::CommandMatch;
using cheats_tools::areas::developer::console::CommandMatchKind;
using cheats_tools::areas::developer::console::CommandTable;
using cheats_tools::areas::developer::console::GameCommand;
using cheats_tools::areas::developer::console::paramTypeCount;
using cheats_tools::areas::developer::console::paramTypeId;

namespace
{
    /**
     * A table of a few of the game's commands, as its two tables give them: the console's, then the script functions'.
     */
    CommandTable sampleTable()
    {
        return CommandTable({ { .name = "ToggleGodMode", .shortName = "tgm", .help = "Toggle god mode", .console = true },
            { .name = "ToggleCollision", .shortName = "tcl", .help = "Toggle collision", .console = true },
            { .name = "ForceWeather", .shortName = "fw", .help = "Force the weather", .console = true },
            { .name = "CenterOnCell", .shortName = "coc", .help = "Go to an interior cell", .console = true },
            { .name = "ToggleMenus", .shortName = "tm", .help = "Show or hide the menus", .console = true },
            // as the game flags them: AddItem runs on player. all the same
            { .name = "AddItem", .help = "Add an item to the inventory", .params = { { .name = "item", .type = 53 }, { .name = "count", .type = 1, .optional = true } } },
            { .name = "GetPos", .help = "", .referenceFunction = true },
            { .name = "SetActorValue", .shortName = "setav", .help = "Set an actor value", .referenceFunction = true },
            { .name = "SetGhost", .help = "Make a reference a ghost, as god mode for it", .referenceFunction = true },
            { .name = "GetGodMode", .help = "Whether god mode is on" },
            { .name = "", .shortName = "nameless" },
            { .name = " ", .shortName = "blank" },
            { .name = "togglegodmode", .shortName = "dup", .help = "A script function of the same name" } });
    }

    /**
     * The names of the matches, in their order.
     */
    std::vector<std::string> names(const std::vector<CommandMatch>& matches)
    {
        std::vector<std::string> result;
        for (const auto& match : matches) {
            result.push_back(match.command->name);
        }
        return result;
    }
}

TEST_CASE("CommandTable: the commands in name order, case ignored, a name once, the console's kept")
{
    const auto table = sampleTable();
    std::vector<std::string> all;
    for (const auto& command : table.commands()) {
        all.push_back(command.name);
    }
    CHECK(all ==
          std::vector<
              std::string>{ "AddItem", "CenterOnCell", "ForceWeather", "GetGodMode", "GetPos", "SetActorValue", "SetGhost", "ToggleCollision", "ToggleGodMode", "ToggleMenus" });

    const auto* god = table.find("ToggleGodMode");
    REQUIRE(god);
    CHECK(god->console);
    CHECK(god->shortName == "tgm");
}

TEST_CASE("CommandTable: a command found by its name or its short name, any case")
{
    const auto table = sampleTable();
    REQUIRE(table.find("tgm"));
    CHECK(table.find("tgm")->name == "ToggleGodMode");
    REQUIRE(table.find("TGM"));
    CHECK(table.find("centeroncell")->shortName == "coc");
    CHECK(table.find("setav")->name == "SetActorValue");
    CHECK_FALSE(table.find("dup"));
    CHECK_FALSE(table.find("nameless"));
    CHECK_FALSE(table.find("blank"));
    CHECK_FALSE(table.find(" "));
    CHECK_FALSE(table.find("nosuchcommand"));
    CHECK_FALSE(table.find(""));

    const auto* additem = table.find("additem");
    REQUIRE(additem);
    REQUIRE(additem->params.size() == 2);
    CHECK(additem->params[1].optional);
    CHECK(paramTypeId(additem->params[0].type) == "invObjectOrFormList");
}

TEST_CASE("CommandTable: a name or short name that starts with the text first, then names that hold it, then help")
{
    const auto table = sampleTable();
    // tgm starts with "tg"; getgodmode and setghost hold it
    CHECK(names(table.match("tg")) == std::vector<std::string>{ "ToggleGodMode", "GetGodMode", "SetGhost" });
    CHECK(names(table.match("ToggleG")) == std::vector<std::string>{ "ToggleGodMode" });
    CHECK(names(table.match("toggle")) == std::vector<std::string>{ "ToggleCollision", "ToggleGodMode", "ToggleMenus" });

    // ToggleGodMode and GetGodMode hold "god" in their names, SetGhost in its help; no name holds "inventory", AddItem's help does
    CHECK(names(table.match("god")) == std::vector<std::string>{ "GetGodMode", "ToggleGodMode", "SetGhost" });
    CHECK(names(table.match("weather")) == std::vector<std::string>{ "ForceWeather" });
    const auto byHelp = table.match("inventory");
    REQUIRE(byHelp.size() == 1);
    CHECK(byHelp[0].command->name == "AddItem");
    CHECK(byHelp[0].kind == CommandMatchKind::Help);

    // "coll" starts no name or short name; ToggleCollision's name holds it
    const auto coll = table.match("coll");
    REQUIRE(coll.size() == 1);
    CHECK(coll[0].command->name == "ToggleCollision");
    CHECK(coll[0].kind == CommandMatchKind::Name);
}

TEST_CASE("CommandTable: the command the text names comes first")
{
    const auto table = sampleTable();
    // tm is ToggleMenus' short name; ToggleGodMode's tgm does not start with it
    const auto tm = table.match("tm");
    REQUIRE_FALSE(tm.empty());
    CHECK(tm[0].command->name == "ToggleMenus");
    CHECK(tm[0].kind == CommandMatchKind::Exact);

    // getgodmode is a name, and GetGodMode comes before the names that start with get
    const auto get = table.match("GetGodMode ");
    REQUIRE_FALSE(get.empty());
    CHECK(get[0].command->name == "GetGodMode");
    CHECK(get[0].kind == CommandMatchKind::Exact);
}

TEST_CASE("CommandTable: no text finds every command, after a reference the reference functions first in each way of matching")
{
    const auto table = sampleTable();
    CHECK(table.match("").size() == table.commands().size());
    CHECK(table.match("   ").size() == table.commands().size());

    const auto afterPlayer = names(table.match("", true));
    CHECK(afterPlayer ==
          std::vector<
              std::string>{ "GetPos", "SetActorValue", "SetGhost", "AddItem", "CenterOnCell", "ForceWeather", "GetGodMode", "ToggleCollision", "ToggleGodMode", "ToggleMenus" });

    // the reference functions first within each way of matching, never a worse match before a better one: SetGhost holds
    // "god" in its help alone, so it stays after the names that hold it
    CHECK(names(table.match("set", true)) == std::vector<std::string>{ "SetActorValue", "SetGhost" });
    CHECK(names(table.match("god", true)) == std::vector<std::string>{ "GetGodMode", "ToggleGodMode", "SetGhost" });
    CHECK(names(table.match("g", true)) == std::vector<std::string>{ "GetPos", "GetGodMode", "SetGhost", "ToggleCollision", "ToggleGodMode", "ToggleMenus", "CenterOnCell" });
}

TEST_CASE("CommandTable: every parameter type named, an unknown one too")
{
    CHECK(paramTypeCount() == 88);
    CHECK(paramTypeId(0) == "char");
    CHECK(paramTypeId(5) == "actorValue");
    CHECK(paramTypeId(8) == "axis");
    CHECK(paramTypeId(33) == "weather");
    CHECK(paramTypeId(87) == "furnEntryType");
    CHECK(paramTypeId(88) == "unknown");
    CHECK(paramTypeId(-1) == "unknown");
}
