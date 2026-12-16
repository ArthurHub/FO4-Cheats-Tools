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

TEST_CASE("Checkpoints: a name whose file a save has already gets a number, case and accents ignored")
{
    const std::vector<std::string> saves{ "Combat test (_8B197FC5)",
        "corvega assembly plant (_8B197FC5)",
        "Corvega Assembly Plant 2 (_8B197FC5)",
        "Caf\xC3\xA9 (_8B197FC5)",
        "No character" };

    CHECK(uniqueSaveName(saves, "Sniper test", "8B197FC5") == "Sniper test");
    CHECK(uniqueSaveName(saves, "COMBAT TEST", "8B197FC5") == "COMBAT TEST 2");
    CHECK(uniqueSaveName(saves, "Corvega Assembly Plant", "8B197FC5") == "Corvega Assembly Plant 3");
    CHECK(uniqueSaveName(saves, "Cafe", "8B197FC5") == "Cafe 2");
    // another character's file is another file
    CHECK(uniqueSaveName(saves, "Combat test", "26BDD57B") == "Combat test");
    CHECK(uniqueSaveName(saves, "No character", "") == "No character 2");
    CHECK(uniqueSaveName({}, "Anything", "8B197FC5") == "Anything");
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

TEST_CASE("Checkpoints: a save deleted takes out the checkpoints of its file, and only those")
{
    std::vector<Checkpoint> checkpoints{ checkpoint("Combat test", "26BDD57B", "2026-12-01T10:00:00"),
        checkpoint("Combat test", "B8ED9118", "2026-12-01T11:00:00"),
        checkpoint("New game", "", "2026-12-02T10:00:00") };

    CHECK(forgetCheckpoint(checkpoints, "combat test (_26bdd57b)") == 1);
    REQUIRE(checkpoints.size() == 2);
    CHECK(checkpoints[0].playerId == "B8ED9118");

    CHECK(forgetCheckpoint(checkpoints, "New game") == 1);
    CHECK(forgetCheckpoint(checkpoints, "Gone (_26BDD57B)") == 0);
    CHECK(checkpoints.size() == 1);
}

TEST_CASE("Checkpoints: the list is the character's and those of no character, whose save is on disk, newest first")
{
    const std::vector<Checkpoint> checkpoints{ checkpoint("Old", "26BDD57B", "2026-12-01T10:00:00"),
        checkpoint("Other character", "B8ED9118", "2026-12-05T10:00:00"),
        checkpoint("New game", "", "2026-12-02T10:00:00"),
        checkpoint("Deleted", "26BDD57B", "2026-12-06T10:00:00"),
        checkpoint("Newest", "26BDD57B", "2026-12-04T10:00:00"),
        checkpoint("Same time", "26BDD57B", "2026-12-04T10:00:00") };
    // the files as saveFileName names them; "Deleted" is left of its own, with no ID, so its checkpoint's file is gone
    const std::vector<std::string>
        saves{ "old (_26BDD57B)", "Other character (_B8ED9118)", "New game", "Newest (_26BDD57B)", "Same time (_26BDD57B)", "Deleted", "Autosave1_26BDD57B_x" };

    CHECK(listedCheckpoints(checkpoints, "26BDD57B", saves) == std::vector<std::size_t>{ 4, 5, 2, 0 });
    CHECK(listedCheckpoints(checkpoints, "B8ED9118", saves) == std::vector<std::size_t>{ 1, 2 });
    CHECK(listedCheckpoints(checkpoints, "26BDD57B", {}).empty());
}

TEST_CASE("Checkpoints: the game's time as a checkpoint keeps it")
{
    CHECK(gameTimeText(2287, 10, 23, 21, 4) == "2287-10-23T21:04");
}
