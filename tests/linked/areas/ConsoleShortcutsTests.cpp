#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>

#include "../TestFolder.h"
#include "../strings/TestTexts.h"
#include "Resources.h"
#include "areas/developer/console/ConsoleActions.h"
#include "areas/developer/console/ConsoleShortcuts.h"
#include "core/common/CommonUtils.h"
#include "files/ModFiles.h"

using namespace cheats_tools::areas::developer::console;

TEST_CASE("ConsoleShortcuts: each [[shortcut]] in the file's order, with its name and commands")
{
    const auto read = parseShortcuts(R"(
[[shortcut]]
name = "God mode"
commands = ["tgm"]

[[shortcut]]
name = "Test setup"
commands = ["tgm", "tcl", "player.additem f 1000"]

[[shortcut]]
name = "One text"
commands = "tai"
)");

    CHECK(read.error.empty());
    CHECK(read.skipped == 0);
    REQUIRE(read.shortcuts.size() == 3);
    CHECK(read.shortcuts[0].name == "God mode");
    CHECK(read.shortcuts[1].commands == std::vector<std::string>{ "tgm", "tcl", "player.additem f 1000" });
    CHECK(read.shortcuts[2].commands == std::vector<std::string>{ "tai" });
}

TEST_CASE("ConsoleShortcuts: one without a name or a command is left out and counted")
{
    const auto read = parseShortcuts(R"(
[[shortcut]]
commands = ["tgm"]

[[shortcut]]
name = "Nothing"
commands = []

[[shortcut]]
name = "Kept"
commands = ["tcl", ""]
)");

    CHECK(read.skipped == 2);
    REQUIRE(read.shortcuts.size() == 1);
    CHECK(read.shortcuts[0].commands == std::vector<std::string>{ "tcl" });
}

TEST_CASE("ConsoleShortcuts: the embedded defaults are read whole, Give back the controls first")
{
    const auto defaults = f4cf::common::getEmbeddedResourceAsStringIfExists(IDR_SHORTCUTS);
    REQUIRE(defaults);
    const auto read = parseShortcuts(*defaults);
    CHECK(read.error.empty());
    CHECK(read.skipped == 0);
    REQUIRE(read.shortcuts.size() >= 2);
    CHECK(read.shortcuts[0].commands == std::vector<std::string>{ "enableplayercontrols" });
}

TEST_CASE("ConsoleShortcuts: a command kept is appended as a shortcut of its own, the file's comments, order and line ends kept")
{
    const std::string file = "# my shortcuts\r\n\r\n[[shortcut]]\r\nname = \"God\" # mine\r\ncommands = [\"tgm\"]\r\n\r\n\r\n";
    const auto kept = keepShortcut(file, "cgf \"Game.RewardPlayerXP\" 5000");
    REQUIRE(kept.error.empty());
    CHECK_FALSE(kept.already);
    CHECK(kept.text ==
          "# my shortcuts\r\n\r\n[[shortcut]]\r\nname = \"God\" # mine\r\ncommands = [\"tgm\"]\r\n\r\n"
          "[[shortcut]]\r\nname = \"cgf \\\"Game.RewardPlayerXP\\\" 5000\"\r\ncommands = [\"cgf \\\"Game.RewardPlayerXP\\\" 5000\"]\r\n");

    const auto read = parseShortcuts(kept.text);
    REQUIRE(read.shortcuts.size() == 2);
    CHECK(read.shortcuts[1].name == "cgf \"Game.RewardPlayerXP\" 5000");
    CHECK(read.shortcuts[1].commands == std::vector<std::string>{ "cgf \"Game.RewardPlayerXP\" 5000" });

    // an empty file gets the shortcut alone, with its line ends
    CHECK(keepShortcut("", "tgm").text == "[[shortcut]]\nname = \"tgm\"\ncommands = [\"tgm\"]\n");
}

TEST_CASE("ConsoleShortcuts: a command a shortcut runs already alone is not kept again, and a file that is not TOML keeps nothing")
{
    const std::string file = "[[shortcut]]\nname = \"God mode on/off\"\ncommands = [\"tgm\"]\n\n[[shortcut]]\nname = \"Setup\"\ncommands = [\"tgm\", \"tcl\"]\n";
    const auto already = keepShortcut(file, "tgm");
    REQUIRE(already.already);
    CHECK(*already.already == "God mode on/off");
    CHECK(already.text.empty());

    // a shortcut that runs it among others is not the same
    CHECK_FALSE(keepShortcut(file, "tcl").already);

    const auto broken = keepShortcut("[[shortcut]\nname = ", "tgm");
    CHECK_FALSE(broken.error.empty());
    CHECK(broken.text.empty());
}

TEST_CASE("ConsoleShortcuts: Keep writes the shipped file where it is missing, appends the command, and keeps it once")
{
    test_texts::loadEnglish();
    const auto folder = test_folder::caseFolder("console-keep");
    std::filesystem::remove_all(folder);
    const auto file = folder / SHORTCUTS_FILE;
    cheats_tools::actions::ActionRegistry registry;
    registerConsoleActions(registry, file);

    const auto kept = registry.run(KEEP_SHORTCUT, { { "command", std::string(" player.additem 0000000a 25 ") } });
    CHECK(kept.status == cheats_tools::actions::ResultStatus::Done);
    const auto read = readShortcuts(file);
    REQUIRE(read.error.empty());
    REQUIRE(read.shortcuts.size() > 1);
    CHECK(read.shortcuts.front().name == "Give back the controls");
    CHECK(read.shortcuts.back().name == "player.additem 0000000a 25");
    CHECK(cheats_tools::files::readModFile(file).text.starts_with("# Console shortcuts"));

    const auto again = registry.run(KEEP_SHORTCUT, { { "command", std::string("player.additem 0000000a 25") } });
    CHECK(again.status == cheats_tools::actions::ResultStatus::Done);
    const auto added = std::ranges::find_if(again.data, [](const auto& value) {
        return value.first == "added";
    });
    REQUIRE(added != again.data.end());
    CHECK(added->second == cheats_tools::actions::Value(false));
    CHECK(readShortcuts(file).shortcuts.size() == read.shortcuts.size());

    CHECK(registry.run(KEEP_SHORTCUT, { { "command", std::string("  ") } }).status == cheats_tools::actions::ResultStatus::Refused);
    CHECK(registry.run(KEEP_SHORTCUT, { { "command", std::string("tgm\ntcl") } }).status == cheats_tools::actions::ResultStatus::Refused);
    std::filesystem::remove_all(folder);
}
