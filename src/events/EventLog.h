#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <string_view>

#include "core/game/GameEventQueue.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::events
{
    using f4cf::game::GameEvent;
    using f4cf::game::GameEventKind;
    using f4cf::game::GameEventKinds;

    /**
     * What Developer » Events watches together, each with a switch of its own.
     */
    enum class EventGroup : std::uint8_t
    {
        Combat,
        Things,
        Items,
        Cells,
        Quests,
        Ai,
        Effects,
        Menus,
    };

    inline constexpr std::array
        EVENT_GROUPS{ EventGroup::Combat, EventGroup::Things, EventGroup::Items, EventGroup::Cells, EventGroup::Quests, EventGroup::Ai, EventGroup::Effects, EventGroup::Menus };

    // a group's id, by which its texts ("events.group.<id>") and devbench know it
    std::string_view groupId(EventGroup group);
    std::optional<EventGroup> groupOf(std::string_view id);
    GameEventKinds kindsOf(EventGroup group);

    // a kind's id, by which its texts ("events.kind.<id>") and devbench know it
    std::string_view kindId(GameEventKind kind);

    // which of its kind's states an event tells of, by which its text ("events.state.<kind>.<state>") is known
    int statesOf(GameEventKind kind);
    std::optional<int> stateOf(const GameEvent& event);

    /**
     * An event as the page and devbench tell it: whom or what it is about, and the rest of it.
     */
    struct EventLine
    {
        // its number, from 1 in the session
        std::uint64_t number = 0;
        GameEvent event;
        std::string about;
        std::string detail;
        // how many events in a row were told the same way, the first of them kept
        int count = 1;
    };

    /**
     * The session's last events, the newest first, at most EVENTS_KEPT. One told as the one before it, at most
     * SAME_WITHIN after, is counted on it, as a script that sets a stage in a loop would fill the list.
     */
    class EventLog
    {
    public:
        static constexpr std::size_t EVENTS_KEPT = 500;
        static constexpr std::chrono::milliseconds SAME_WITHIN{ 1000 };
        static constexpr std::chrono::milliseconds UNSAID_WITHIN{ 1 };

        void add(GameEvent event, std::string about, std::string detail);
        void clear();

        [[nodiscard]] const std::deque<EventLine>& lines() const
        {
            return _lines;
        }

        // the last event's number, 0 for none in the session
        [[nodiscard]] std::uint64_t last() const
        {
            return _last;
        }

    private:
        std::deque<EventLine> _lines;
        std::uint64_t _last = 0;
        // when the last event of the newest line came
        std::chrono::steady_clock::time_point _lastTime;
    };
}
