#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>

#include "areas/developer/console/CommandHistory.h"

using cheats_tools::areas::developer::console::CommandHistory;

TEST_CASE("CommandHistory: a repeat moves to the newest, and the oldest go past the capacity")
{
    CommandHistory history(3);
    history.add("tgm");
    history.add("tcl");
    history.add("tgm");
    CHECK(history.commands() == std::vector<std::string>{ "tcl", "tgm" });

    history.add("a");
    history.add("b");
    CHECK(history.commands() == std::vector<std::string>{ "tgm", "a", "b" });

    history.add("   ");
    history.add("two\nlines");
    CHECK(history.commands().size() == 3);
}

TEST_CASE("CommandHistory: Earlier goes back from the newest, and Later comes forward to an empty line")
{
    CommandHistory history;
    CHECK_FALSE(history.earlier());
    history.add("first");
    history.add("second");

    CHECK(history.hasEarlier());
    CHECK_FALSE(history.hasLater());
    CHECK(history.earlier() == "second");
    CHECK(history.earlier() == "first");
    CHECK_FALSE(history.hasEarlier());
    CHECK_FALSE(history.earlier());
    CHECK(history.later() == "second");
    CHECK(history.later() == "");
    CHECK_FALSE(history.later());

    history.earlier();
    history.add("third");
    CHECK(history.earlier() == "third");
}

TEST_CASE("CommandHistory: Later past the newest gives back the line that was being typed as Earlier left it")
{
    CommandHistory history;
    history.add("tgm");
    history.add("tcl");
    CHECK(history.earlier("player.addi") == "tcl");
    CHECK(history.earlier("tcl") == "tgm");
    CHECK(history.later() == "tcl");
    CHECK(history.later() == "player.addi");
    CHECK_FALSE(history.later());

    // the line is kept once: a second round back from the newest keeps the new one
    CHECK(history.earlier("coc") == "tcl");
    CHECK(history.later() == "coc");
}

TEST_CASE("CommandHistory: saved to a file and read back, a missing file an empty history")
{
    const auto path = std::filesystem::temp_directory_path() / "CheatsToolsFO4VR_CommandHistoryTests.txt";
    std::filesystem::remove(path);

    CommandHistory missing;
    missing.load(path);
    CHECK(missing.commands().empty());

    CommandHistory history;
    history.add("tgm");
    history.add("player.additem f 100");
    REQUIRE(history.save(path));

    CommandHistory loaded;
    loaded.load(path);
    CHECK(loaded.commands() == history.commands());
    std::filesystem::remove(path);
}
