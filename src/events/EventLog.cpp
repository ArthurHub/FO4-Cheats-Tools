#include "EventLog.h"

#include <algorithm>
#include <utility>

namespace cheats_tools::events
{
    namespace
    {
        using enum GameEventKind;

        constexpr std::array<std::string_view, EVENT_GROUPS.size()> GROUP_IDS{ "combat", "things", "items", "cells", "quests", "ai", "effects", "menus" };

        constexpr std::array<std::string_view, f4cf::game::GAME_EVENT_KINDS> KIND_IDS{ "hit",
            "death",
            "combat",
            "bleedout",
            "limb",
            "activate",
            "openClose",
            "lock",
            "furniture",
            "trigger",
            "grab",
            "equip",
            "itemMoved",
            "cellAttach",
            "cellLoaded",
            "location",
            "saveLoaded",
            "reset",
            "quest",
            "stage",
            "scene",
            "line",
            "package",
            "effect",
            "spell",
            "menu" };
    }

    std::string_view groupId(const EventGroup group)
    {
        return GROUP_IDS[static_cast<std::size_t>(group)];
    }

    std::optional<EventGroup> groupOf(const std::string_view id)
    {
        const auto found = std::ranges::find(GROUP_IDS, id);
        return found == GROUP_IDS.end() ? std::nullopt : std::optional(static_cast<EventGroup>(found - GROUP_IDS.begin()));
    }

    /**
     * The kinds of events a group has; each kind is in one group.
     */
    GameEventKinds kindsOf(const EventGroup group)
    {
        switch (group) {
        case EventGroup::Combat:
            return { Hit, Death, Combat, Bleedout, LimbCrippled };
        case EventGroup::Things:
            return { Activate, OpenClose, Lock, Furniture, Trigger, Grab };
        case EventGroup::Items:
            return { Equip, ItemMoved };
        case EventGroup::Cells:
            return { CellAttach, CellLoaded, Location, SaveLoaded, Reset };
        case EventGroup::Quests:
            return { QuestStartStop, QuestStage, Scene, Line };
        case EventGroup::Ai:
            return { Package };
        case EventGroup::Effects:
            return { Effect, SpellCast };
        case EventGroup::Menus:
            return { Menu };
        }
        return {};
    }

    std::string_view kindId(const GameEventKind kind)
    {
        return KIND_IDS[static_cast<std::size_t>(kind)];
    }

    /**
     * How many states a kind tells apart, 0 for one that has nothing to tell: "opened" and "closed", or the four steps of a
     * cell coming and going.
     */
    int statesOf(const GameEventKind kind)
    {
        switch (kind) {
        case Death:
        case OpenClose:
        case Lock:
        case Furniture:
        case Trigger:
        case Grab:
        case Equip:
        case QuestStartStop:
        case Scene:
        case Line:
        case Effect:
        case Menu:
            return 2;
        case Combat:
        case Package:
            return 3;
        case CellAttach:
            return 4;
        default:
            return 0;
        }
    }

    /**
     * The state an event tells of, from its flag or its number; none for a kind without states or a number the game is not
     * known to send.
     */
    std::optional<int> stateOf(const GameEvent& event)
    {
        const int states = statesOf(event.kind);
        const bool byNumber = states > 2 || event.kind == Scene || event.kind == Line;
        const int state = byNumber ? event.number : (event.flag ? 1 : 0);
        return state >= 0 && state < states ? std::optional(state) : std::nullopt;
    }

    /**
     * Adds an event, or counts it on the newest where it is told the same. A line of dialogue that ends as it begins was not
     * said, as a radio station out of reach goes through all of its own many times a second: neither is kept.
     */
    void EventLog::add(GameEvent event, std::string about, std::string detail)
    {
        ++_last;
        const auto since = event.time - std::exchange(_lastTime, event.time);
        if (event.kind == Line && event.number == 1) {
            const auto begun = std::ranges::find_if(_lines, [&](const EventLine& line) {
                return event.time - line.event.time > UNSAID_WITHIN ||
                       (line.event.kind == Line && line.event.number == 0 && line.event.subject == event.subject && line.event.form == event.form);
            });
            if (begun != _lines.end() && event.time - begun->event.time <= UNSAID_WITHIN) {
                if (--begun->count == 0) {
                    _lines.erase(begun);
                }
                return;
            }
        }
        if (!_lines.empty() && since <= SAME_WITHIN) {
            auto& newest = _lines.front();
            if (newest.event.kind == event.kind && newest.about == about && newest.detail == detail) {
                ++newest.count;
                return;
            }
        }
        _lines.push_front({ .number = _last, .event = std::move(event), .about = std::move(about), .detail = std::move(detail) });
        if (_lines.size() > EVENTS_KEPT) {
            _lines.pop_back();
        }
    }

    /**
     * Empties the list; the numbers go on, so who asks for those after one misses none.
     */
    void EventLog::clear()
    {
        _lines.clear();
    }
}
