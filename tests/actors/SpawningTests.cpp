#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <numbers>
#include <string_view>
#include <vector>

#include "actors/Spawning.h"

using namespace cheats_tools::actors;
using Catch::Approx;

TEST_CASE("Spawning: a race's kind is the first actor type keyword it has")
{
    CHECK(npcTypeOf({ "ActorTypeNPC" }) == NpcType::Humans);
    CHECK(npcTypeOf({ "ActorTypeNPC", "ActorTypeSynth" }) == NpcType::Synths);
    CHECK(npcTypeOf({ "ActorTypeNPC", "ActorTypeGhoul" }) == NpcType::Ghouls);
    CHECK(npcTypeOf({ "ActorTypeFeralGhoul" }) == NpcType::Ghouls);
    CHECK(npcTypeOf({ "actortypesupermutant" }) == NpcType::SuperMutants);
    CHECK(npcTypeOf({ "ActorTypeRobot" }) == NpcType::Robots);
    CHECK(npcTypeOf({ "ImmuneParalysis", "isVertibird" }) == NpcType::Robots);
    CHECK(npcTypeOf({ "ActorTypeTurret", "ImmuneParalysis" }) == NpcType::Robots);
    CHECK(npcTypeOf({ "ActorTypeLibertyPrime" }) == NpcType::Robots);
    CHECK(npcTypeOf({ "ActorTypeSuperMutantBehemoth" }) == NpcType::SuperMutants);
    CHECK(npcTypeOf({ "DLC03AchievementCreaturesKeyword", "ImmuneParalysis" }) == NpcType::Creatures);
    CHECK(npcTypeOf({ "ActorTypeAnimal" }) == NpcType::Creatures);
    CHECK(npcTypeOf({ "ActorTypeCreature", "ActorTypeMirelurk" }) == NpcType::Creatures);
    CHECK(npcTypeOf({ "SomeModKeyword" }) == NpcType::Other);
    CHECK(npcTypeOf({}) == NpcType::Other);
    CHECK(npcTypeId(NpcType::SuperMutants) == "superMutants");
}

TEST_CASE("Spawning: a disposition by its id")
{
    CHECK(dispositionById("ally") == Disposition::Ally);
    CHECK(dispositionById("default") == Disposition::Default);
    CHECK(dispositionById("foe") == Disposition::Foe);
    CHECK_FALSE(dispositionById("companion").has_value());
    CHECK(dispositionId(Disposition::Foe) == "foe");
}

TEST_CASE("Spawning: one actor stands alone in front of the player")
{
    const auto spots = spawnSpots(1);
    REQUIRE(spots.size() == 1);
    CHECK(spots[0].forward == Approx(FIRST_ROW_DISTANCE));
    CHECK(spots[0].right == Approx(0.0f));
}

TEST_CASE("Spawning: a count stands in centered rows of five, each next row further")
{
    const auto spots = spawnSpots(7);
    REQUIRE(spots.size() == 7);
    // the first row: five across, centered
    CHECK(spots[0].right == Approx(-2.0f * COLUMN_SPACING));
    CHECK(spots[2].right == Approx(0.0f));
    CHECK(spots[4].right == Approx(2.0f * COLUMN_SPACING));
    CHECK(spots[4].forward == Approx(FIRST_ROW_DISTANCE));
    // the second row: two, centered, a row further
    CHECK(spots[5].forward == Approx(FIRST_ROW_DISTANCE + ROW_SPACING));
    CHECK(spots[5].right == Approx(-0.5f * COLUMN_SPACING));
    CHECK(spots[6].right == Approx(0.5f * COLUMN_SPACING));
}

TEST_CASE("Spawning: the count is held to 1 to 25")
{
    CHECK(spawnSpots(0).size() == 1);
    CHECK(spawnSpots(100).size() == static_cast<std::size_t>(MAX_SPAWN_COUNT));
    CHECK(spawnSpots(100).back().forward == Approx(FIRST_ROW_DISTANCE + 4.0f * ROW_SPACING));
}

TEST_CASE("Spawning: a spot turns with the player's heading")
{
    const SpawnSpot spot{ .forward = 100.0f, .right = 10.0f };
    // facing north (+y), right is east (+x)
    auto offset = worldOffset(spot, 0.0f);
    CHECK(offset.x == Approx(10.0f));
    CHECK(offset.y == Approx(100.0f));
    // facing east (+x), right is south (-y)
    offset = worldOffset(spot, std::numbers::pi_v<float> / 2.0f);
    CHECK(offset.x == Approx(100.0f));
    CHECK(offset.y == Approx(-10.0f).margin(1e-4));
}

TEST_CASE("Spawning: a frame's spots, the middle first, then out to the sides, then a row further")
{
    const auto spots = frameSpots();
    REQUIRE(spots.size() == static_cast<std::size_t>(FRAME_ROW_SIZE * FRAME_ROWS));
    CHECK(spots[0].forward == Approx(FIRST_ROW_DISTANCE));
    CHECK(spots[0].right == Approx(0.0f));
    CHECK(spots[1].right == Approx(FRAME_SPACING));
    CHECK(spots[2].right == Approx(-FRAME_SPACING));
    CHECK(spots[3].right == Approx(2.0f * FRAME_SPACING));
    CHECK(spots[4].right == Approx(-2.0f * FRAME_SPACING));
    CHECK(spots[5].forward == Approx(FIRST_ROW_DISTANCE + FRAME_SPACING));
    CHECK(spots[5].right == Approx(0.0f));
}

TEST_CASE("Spawning: a frame goes to the first spot no frame stands near")
{
    // facing east: ahead is +x, the right -y
    const float east = std::numbers::pi_v<float> / 2.0f;
    CHECK(freeFrameSpot({}, east).right == Approx(0.0f));

    // a frame 3 m ahead, a little off: the spot to the right
    auto spot = freeFrameSpot({ { .x = FIRST_ROW_DISTANCE + 20.0f, .y = 10.0f } }, east);
    CHECK(spot.forward == Approx(FIRST_ROW_DISTANCE));
    CHECK(spot.right == Approx(FRAME_SPACING));

    // a frame beyond the clearance leaves the middle free
    spot = freeFrameSpot({ { .x = FIRST_ROW_DISTANCE, .y = FRAME_CLEARANCE + 1.0f } }, east);
    CHECK(spot.right == Approx(0.0f));

    // the middle and the right taken: the left
    spot = freeFrameSpot({ { .x = FIRST_ROW_DISTANCE, .y = 0.0f }, { .x = FIRST_ROW_DISTANCE, .y = -FRAME_SPACING } }, east);
    CHECK(spot.right == Approx(-FRAME_SPACING));
}

TEST_CASE("Spawning: with every frame spot taken, the first")
{
    std::vector<WorldOffset> frames;
    for (const auto& spot : frameSpots()) {
        frames.push_back(worldOffset(spot, 0.0f));
    }
    const auto spot = freeFrameSpot(frames, 0.0f);
    CHECK(spot.forward == Approx(FIRST_ROW_DISTANCE));
    CHECK(spot.right == Approx(0.0f));
}
