#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>
#include <vector>

#include "session/CheckpointsFile.h"

using namespace cheats_tools::session;

TEST_CASE("CheckpointsFile: each [[checkpoint]] in the file's order, one with no name left out and counted")
{
    const auto read = parseCheckpoints(R"(
[[checkpoint]]
name = "Combat test"
playerId = "26BDD57B"
character = "Nora"
place = "Corvega Assembly Plant"
gameTime = "2287-10-23T21:14"
saved = "2026-12-06T09:41:05"

[[checkpoint]]
place = "Nowhere"

[[checkpoint]]
name = "Bare"
)");

    CHECK(read.error.empty());
    CHECK(read.skipped == 1);
    REQUIRE(read.checkpoints.size() == 2);
    CHECK(read.checkpoints[0].playerId == "26BDD57B");
    CHECK(read.checkpoints[0].place == "Corvega Assembly Plant");
    CHECK(read.checkpoints[0].gameTime == "2287-10-23T21:14");
    CHECK(read.checkpoints[1].name == "Bare");
    CHECK(read.checkpoints[1].playerId.empty());
}

TEST_CASE("CheckpointsFile: a file that is not TOML says where, with no checkpoints")
{
    const auto read = parseCheckpoints("[[checkpoint]]\nname = \"Combat test\"\nplace = \n");

    CHECK(read.error.starts_with("line 3:"));
    CHECK(read.checkpoints.empty());
}

TEST_CASE("CheckpointsFile: written, checkpoints read back whole, missing read as none")
{
    const auto folder = std::filesystem::temp_directory_path() / "CheatsToolsFO4VR-checkpoints-tests";
    std::filesystem::remove_all(folder);
    const auto file = folder / CHECKPOINTS_FILE;
    const auto missing = readCheckpoints(file);
    CHECK(missing.error.empty());
    CHECK(missing.checkpoints.empty());

    const std::vector<Checkpoint> checkpoints{
        { .name = "Quote \"test\"", .playerId = "26BDD57B", .character = "Nora", .place = "Caf\xC3\xA9 \\ Diner", .gameTime = "2287-10-23T21:14", .saved = "2026-12-06T09:41:05" },
        { .name = "No character" }
    };
    REQUIRE(writeCheckpoints(file, checkpoints).empty());

    const auto read = readCheckpoints(file);
    CHECK(read.error.empty());
    REQUIRE(read.checkpoints.size() == 2);
    CHECK(read.checkpoints[0].name == "Quote \"test\"");
    CHECK(read.checkpoints[0].place == "Caf\xC3\xA9 \\ Diner");
    CHECK(read.checkpoints[0].saved == "2026-12-06T09:41:05");
    CHECK(read.checkpoints[1].name == "No character");
    CHECK(read.checkpoints[1].playerId.empty());
    std::filesystem::remove_all(folder);
}
