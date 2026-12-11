#include <catch2/catch_test_macros.hpp>

#include "player/Relation.h"

using namespace cheats_tools::player;

TEST_CASE("Relation: each relation sets the engine's fight reaction Papyrus SetEnemy and SetAlly set")
{
    CHECK(fightReactionOf(Relation::Enemy) == 1);
    CHECK(fightReactionOf(Relation::Neutral) == 0);
    CHECK(fightReactionOf(Relation::Ally) == 2);
    CHECK(fightReactionOf(Relation::Friend) == 3);
}

TEST_CASE("Relation: a fight reaction reads as its relation, and back")
{
    for (int place = 0; place < static_cast<int>(RELATION_COUNT); ++place) {
        const auto relation = static_cast<Relation>(place);
        CHECK(relationOf(fightReactionOf(relation), false) == relation);
    }
}

TEST_CASE("Relation: a faction that holds the player an enemy or expelled reads Enemy, whatever its reaction")
{
    CHECK(relationOf(FIGHT_FRIEND, true) == Relation::Enemy);
    CHECK(relationOf(FIGHT_NEUTRAL, true) == Relation::Enemy);
}

TEST_CASE("Relation: a reaction the engine does not name reads Neutral")
{
    CHECK(relationOf(7, false) == Relation::Neutral);
    CHECK(relationOf(-1, false) == Relation::Neutral);
}

TEST_CASE("Relation: a stepper's place is a relation in the stepper's order, none out of range")
{
    CHECK(relationAt(0) == Relation::Enemy);
    CHECK(relationAt(3) == Relation::Friend);
    CHECK_FALSE(relationAt(4));
    CHECK_FALSE(relationAt(-1));
}
