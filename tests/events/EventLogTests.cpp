#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <set>
#include <string>

#include "events/EventLog.h"

using namespace cheats_tools::events;
using namespace std::chrono_literals;

namespace
{
    GameEvent at(const std::chrono::milliseconds time, const GameEventKind kind = GameEventKind::Activate)
    {
        return { .kind = kind, .time = std::chrono::steady_clock::time_point(time) };
    }
}

TEST_CASE("Events: each kind is in one group, and has an id of its own")
{
    std::uint64_t seen = 0;
    for (const auto group : EVENT_GROUPS) {
        const auto kinds = kindsOf(group).bits();
        CHECK((seen & kinds) == 0);
        seen |= kinds;
        CHECK(groupOf(groupId(group)) == group);
    }
    CHECK(seen == GameEventKinds::all().bits());
    CHECK_FALSE(groupOf("nothing"));

    std::set<std::string> ids;
    for (std::size_t kind = 0; kind < f4cf::game::GAME_EVENT_KINDS; ++kind) {
        ids.emplace(kindId(static_cast<GameEventKind>(kind)));
    }
    CHECK(ids.size() == f4cf::game::GAME_EVENT_KINDS);
    CHECK_FALSE(ids.contains(""));
}

TEST_CASE("Events: the newest first, those told the same in a row counted, the numbers going on past a clear")
{
    EventLog log;
    log.add(at(0ms), "A door", "opened");
    log.add(at(100ms), "A door", "opened");
    log.add(at(900ms), "A door", "opened");
    log.add(at(2500ms), "A door", "opened");
    log.add(at(2600ms), "A safe", "opened");
    REQUIRE(log.lines().size() == 3);
    CHECK(log.lines()[0].about == "A safe");
    CHECK(log.lines()[0].number == 5);
    CHECK(log.lines()[1].count == 1);
    CHECK(log.lines()[2].count == 3);
    CHECK(log.lines()[2].number == 1);

    log.clear();
    CHECK(log.lines().empty());
    CHECK(log.last() == 5);
    log.add(at(2700ms), "A safe", "opened");
    CHECK(log.lines()[0].number == 6);
}

TEST_CASE("Events: a line of dialogue that ends as it begins is not kept")
{
    EventLog log;
    const auto line = [&](const std::chrono::milliseconds time, const int state, const std::uint32_t form) {
        auto event = at(time, GameEventKind::Line);
        event.number = state;
        event.form = form;
        log.add(event, "Radio", (state == 0 ? "begins " : "ends ") + std::to_string(form));
    };
    line(0ms, 0, 1);
    line(0ms, 1, 1);
    CHECK(log.lines().empty());
    // two at once
    line(5ms, 0, 3);
    line(5ms, 0, 4);
    line(5ms, 1, 3);
    line(5ms, 1, 4);
    CHECK(log.lines().empty());
    // the same one twice at once
    line(7ms, 0, 5);
    line(7ms, 0, 5);
    line(7ms, 1, 5);
    line(7ms, 1, 5);
    CHECK(log.lines().empty());
    line(10ms, 0, 2);
    line(900ms, 1, 2);
    CHECK(log.lines().size() == 2);
    CHECK(log.last() == 12);
}

TEST_CASE("Events: only the last are kept")
{
    EventLog log;
    for (int event = 0; event < 600; ++event) {
        log.add(at(1ms), std::to_string(event), "");
    }
    CHECK(log.lines().size() == EventLog::EVENTS_KEPT);
    CHECK(log.lines().back().about == "100");
}

TEST_CASE("Events: a state is the event's flag, or its number where the kind has more")
{
    CHECK(stateOf({ .kind = GameEventKind::OpenClose, .flag = true }) == 1);
    CHECK(stateOf({ .kind = GameEventKind::OpenClose, .number = 1 }) == 0);
    CHECK(stateOf({ .kind = GameEventKind::CellAttach, .number = 3 }) == 3);
    CHECK(stateOf({ .kind = GameEventKind::Scene, .number = 1 }) == 1);
    CHECK_FALSE(stateOf({ .kind = GameEventKind::Combat, .number = 7 }));
    CHECK_FALSE(stateOf({ .kind = GameEventKind::Hit }));
}
