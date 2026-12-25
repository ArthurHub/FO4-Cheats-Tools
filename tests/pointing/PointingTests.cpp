#include <array>
#include <cstdint>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "pointing/Pointing.h"

using namespace cheats_tools::pointing;

TEST_CASE("Pointing: where a spawn goes by its id, both ways")
{
    CHECK(whereById("inFront") == Where::InFront);
    CHECK(whereById("pointed") == Where::Pointed);
    CHECK_FALSE(whereById("").has_value());
    CHECK(whereId(Where::Pointed) == "pointed");
}

TEST_CASE("Pointing: the thumbstick turns what is placed, the further the faster, not while it rests")
{
    CHECK(turnedBy(0.0f, 0.01f) == 0.0f);
    CHECK(turnedBy(-0.2f, 0.01f) == 0.0f);
    CHECK(turnedBy(1.0f, 0.01f) > turnedBy(0.6f, 0.01f) * 2.0f);
    CHECK(turnedBy(-1.0f, 0.01f) == -turnedBy(1.0f, 0.01f));
    CHECK(turnedBy(1.0f, 5.0f) == turnedBy(1.0f, 0.1f));
}

TEST_CASE("Pointing: a press counts as it is let go, and not the one that started the pointing")
{
    PressWatch watch;
    // the trigger that pressed the row, still down
    CHECK_FALSE(watch.update(true));
    CHECK_FALSE(watch.update(false));
    // a press of its own
    CHECK_FALSE(watch.update(true));
    CHECK_FALSE(watch.update(true));
    CHECK(watch.update(false));
    CHECK_FALSE(watch.update(false));
}

TEST_CASE("Pointing: a button that was up as it began is pressed at once")
{
    PressWatch watch;
    CHECK_FALSE(watch.update(false));
    CHECK_FALSE(watch.update(true));
    CHECK(watch.update(false));
}

TEST_CASE("Pointing: the nearest thing is picked, then the one behind the pick, and the nearest after the last")
{
    constexpr std::array<std::uint32_t, 3> met{ 10, 20, 30 };
    CHECK(nextThing(met, 0) == 0);
    CHECK(nextThing(met, 99) == 0);
    CHECK(nextThing(met, 10) == 1);
    CHECK(nextThing(met, 20) == 2);
    CHECK(nextThing(met, 30) == 0);
    CHECK(nextThing({}, 10) == 0);
}

TEST_CASE("Pointing: a ray's distance to a box it meets, and none for one beside it, behind it or around its start")
{
    constexpr std::array half{ 1.0f, 2.0f, 3.0f };
    constexpr std::array ahead{ 0.0f, 1.0f, 0.0f };
    CHECK(distanceToBox({ 0.0f, -10.0f, 0.0f }, ahead, half) == Catch::Approx(8.0f));
    CHECK(distanceToBox({ 0.9f, -10.0f, -2.9f }, ahead, half) == Catch::Approx(8.0f));
    CHECK_FALSE(distanceToBox({ 1.1f, -10.0f, 0.0f }, ahead, half).has_value());
    CHECK_FALSE(distanceToBox({ 0.0f, 10.0f, 0.0f }, ahead, half).has_value());
    CHECK_FALSE(distanceToBox({ 0.0f, 0.0f, 0.0f }, ahead, half).has_value());
    // slanted, into its left side
    CHECK(distanceToBox({ -5.0f, -4.0f, 0.0f }, { 0.70710678f, 0.70710678f, 0.0f }, half) == Catch::Approx(5.6568542f));
    CHECK_FALSE(distanceToBox({ -5.0f, 0.0f, 0.0f }, { 0.70710678f, 0.70710678f, 0.0f }, half).has_value());
}
