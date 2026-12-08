#include <catch2/catch_test_macros.hpp>

#include "session/Checkpoints.h"

using namespace cheats_tools::session;

namespace
{
    /**
     * A checkpoint of a name, a player and when it was saved.
     */
    Checkpoint checkpoint(const std::string& name, const std::string& playerId, const std::string& saved)
    {
        return { .name = name, .playerId = playerId, .character = "Nora", .place = "Sanctuary", .gameTime = "2287-10-23T09:00", .saved = saved };
    }
}

TEST_CASE("Checkpoints: two names are one save's with case and accents ignored")
{
    CHECK(sameSaveName("Combat test", "COMBAT TEST"));
    CHECK(sameSaveName("Caf\xC3\xA9", "cafe"));
    CHECK_FALSE(sameSaveName("Combat test", "Combat test 2"));
}

TEST_CASE("Checkpoints: a checkpoint kept goes last, in place of one of the same name")
{
    std::vector<Checkpoint> checkpoints{ checkpoint("Combat test", "26BDD57B", "2026-12-01T10:00:00"), checkpoint("Sniper test", "26BDD57B", "2026-12-01T11:00:00") };

    keepCheckpoint(checkpoints, checkpoint("combat TEST", "26BDD57B", "2026-12-02T09:00:00"));

    REQUIRE(checkpoints.size() == 2);
    CHECK(checkpoints[0].name == "Sniper test");
    CHECK(checkpoints[1].name == "combat TEST");
    CHECK(checkpoints[1].saved == "2026-12-02T09:00:00");

    keepCheckpoint(checkpoints, checkpoint("Vault test", "26BDD57B", "2026-12-03T09:00:00"));
    CHECK(checkpoints.size() == 3);
}

TEST_CASE("Checkpoints: the list is the character's and those of no character, whose save is on disk, newest first")
{
    const std::vector<Checkpoint> checkpoints{ checkpoint("Old", "26BDD57B", "2026-12-01T10:00:00"),
        checkpoint("Other character", "B8ED9118", "2026-12-05T10:00:00"),
        checkpoint("New game", "", "2026-12-02T10:00:00"),
        checkpoint("Deleted", "26BDD57B", "2026-12-06T10:00:00"),
        checkpoint("Newest", "26BDD57B", "2026-12-04T10:00:00"),
        checkpoint("Same time", "26BDD57B", "2026-12-04T10:00:00") };
    const std::vector<std::string> saves{ "old", "Other character", "New game", "Newest", "Same time", "Autosave1_26BDD57B_x" };

    CHECK(listedCheckpoints(checkpoints, "26BDD57B", saves) == std::vector<std::size_t>{ 4, 5, 2, 0 });
    CHECK(listedCheckpoints(checkpoints, "B8ED9118", saves) == std::vector<std::size_t>{ 1, 2 });
    CHECK(listedCheckpoints(checkpoints, "26BDD57B", {}).empty());
}

TEST_CASE("Checkpoints: the game's time and a player ID as a checkpoint keeps them")
{
    CHECK(gameTimeText(2287, 10, 23, 21, 4) == "2287-10-23T21:04");
    CHECK(playerIdText(0x26BDD57B) == "26BDD57B");
    CHECK(playerIdText(0x9D5A0EC) == "09D5A0EC");
    CHECK(playerIdText(0).empty());
}
