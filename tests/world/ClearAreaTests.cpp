#include <catch2/catch_test_macros.hpp>

#include "world/ClearArea.h"

using namespace cheats_tools::world;

TEST_CASE("ClearArea: kill and pacify take the living, resurrect the dead")
{
    CHECK(takes(ClearArea::Kill, {}) == Taken::Yes);
    CHECK(takes(ClearArea::Pacify, {}) == Taken::Yes);
    CHECK(takes(ClearArea::Resurrect, {}) == Taken::Nothing);

    const ActorFacts dead{ .dead = true };
    CHECK(takes(ClearArea::Kill, dead) == Taken::Nothing);
    CHECK(takes(ClearArea::Pacify, dead) == Taken::Nothing);
    CHECK(takes(ClearArea::Resurrect, dead) == Taken::Yes);
}

TEST_CASE("ClearArea: one placed dead is not resurrected, one at peace not pacified, and it is still killed")
{
    CHECK(takes(ClearArea::Resurrect, { .dead = true, .placedDead = true }) == Taken::Nothing);
    CHECK(takes(ClearArea::Pacify, { .pacified = true }) == Taken::Nothing);
    CHECK(takes(ClearArea::Kill, { .pacified = true }) == Taken::Yes);
}

TEST_CASE("ClearArea: a companion and one a quest needs are left out, and not told of where there is nothing to do")
{
    for (const auto what : { ClearArea::Kill, ClearArea::Pacify }) {
        CHECK(takes(what, { .companion = true }) == Taken::LeftOut);
        CHECK(takes(what, { .questCritical = true }) == Taken::LeftOut);
    }
    CHECK(takes(ClearArea::Resurrect, { .dead = true, .questCritical = true }) == Taken::LeftOut);
    CHECK(takes(ClearArea::Kill, { .dead = true, .companion = true }) == Taken::Nothing);
    CHECK(takes(ClearArea::Pacify, { .pacified = true, .companion = true }) == Taken::Nothing);
}

TEST_CASE("ClearArea: names are counted, the most first, then by name")
{
    CHECK(countNames({}).empty());
    CHECK(countNames({ "Raider", "Radroach", "Raider", "Mongrel" }) == std::vector<NameCount>{ { "Raider", 2 }, { "Mongrel", 1 }, { "Radroach", 1 } });
}
