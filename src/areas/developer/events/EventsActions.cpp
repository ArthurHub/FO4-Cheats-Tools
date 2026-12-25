#include "EventsActions.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "actions/Switches.h"
#include "areas/GameForms.h"
#include "areas/target/TargetActions.h"
#include "core/common/Texts.h"
#include "core/game/BodyParts.h"
#include "core/game/GameEvents.h"
#include "core/game/GameText.h"
#include "core/game/Places.h"
#include "core/game/Spells.h"
#include "search/Search.h"
#include "tool/DevBenchTool.h"
#include "tool/QueryArgs.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::developer::events::WATCH;
    using cheats_tools::events::EVENT_GROUPS;
    using cheats_tools::events::EventGroup;
    using cheats_tools::events::EventLine;
    using cheats_tools::events::EventLog;
    using cheats_tools::events::GameEvent;
    using cheats_tools::events::GameEventKind;
    using cheats_tools::events::GameEventKinds;
    using cheats_tools::events::kindId;

    constexpr std::uint32_t PLAYER_REFERENCE = 0x14;

    bool g_on = false;
    bool g_targetOnly = false;
    // the groups watched while on: an AI package or an effect changes many times a second in a full cell, so not those at first
    std::vector g_groups{ EventGroup::Combat, EventGroup::Things, EventGroup::Items, EventGroup::Cells, EventGroup::Quests, EventGroup::Menus };
    EventLog g_log;

    /**
     * What a form of an event is called: "You", a reference by the name the player sees, else its base's, a cell by its
     * name, any other by its name or editor ID; each with its form ID, which alone names one that is gone. Empty for 0.
     */
    std::string formText(const std::uint32_t formId)
    {
        if (formId == 0) {
            return {};
        }
        if (formId == PLAYER_REFERENCE) {
            return common::text("events.you");
        }
        const auto id = std::format("{:08X}", formId);
        const auto form = RE::TESForm::GetFormByID(formId);
        if (!form) {
            return id;
        }
        std::string name;
        if (const auto reference = form->As<RE::TESObjectREFR>()) {
            if (const auto shown = reference->GetDisplayFullName(); shown && *shown) {
                name = cheats_tools::items::withoutTag(f4cf::game::gameTextToUtf8(shown));
            } else if (const auto base = reference->GetObjectReference()) {
                name = cheats_tools::areas::nameOrId(*base);
                // a base with no name kept says no more than the reference's own ID
                if (name == std::format("{:08X}", base->GetFormID())) {
                    return id;
                }
            }
        } else if (const auto cell = form->As<RE::TESObjectCELL>()) {
            name = f4cf::game::getCellName(*cell);
        }
        if (name.empty()) {
            name = cheats_tools::areas::nameOrId(*form);
        }
        return name == id ? id : name + " " + id;
    }

    /**
     * The magic effect an event names by its number on the one it is on; empty once it is gone, as it often is when put off.
     */
    std::string effectText(const GameEvent& event)
    {
        const auto reference = RE::TESForm::GetFormByID<RE::TESObjectREFR>(event.subject);
        const auto actor = reference ? reference->As<RE::Actor>() : nullptr;
        if (!actor) {
            return {};
        }
        for (const auto effect : f4cf::game::getActiveEffects(*actor)) {
            if (effect->uniqueID == event.number && effect->effect && effect->effect->effectSetting) {
                return formText(effect->effect->effectSetting->formID);
            }
        }
        return {};
    }

    /**
     * The limb a crippled condition is of ("left arm"), or the condition where it is none of a human's.
     */
    std::string limbText(const std::uint32_t formId)
    {
        const auto condition = RE::TESForm::GetFormByID<RE::ActorValueInfo>(formId);
        const auto limb = f4cf::game::limbOfCondition(condition, *RE::ActorValue::GetSingleton());
        return limb && *limb != f4cf::game::Limb::Other ? common::text(std::format("debug.limb.{}", f4cf::game::limbId(*limb))) : formText(formId);
    }

    /**
     * Whom or what an event is about: its reference, else its record, else the menu.
     */
    std::string aboutText(const GameEvent& event)
    {
        if (event.subject != 0) {
            return formText(event.subject);
        }
        if (event.kind == GameEventKind::ItemMoved) {
            return common::text("events.noOne");
        }
        return event.form != 0 ? formText(event.form) : event.text;
    }

    /**
     * The rest of an event: what of its kind it was ("opened", "searches"), then what else is in it, by whom, with what and
     * how much.
     */
    std::string detailText(const GameEvent& event)
    {
        std::vector<std::string> parts;
        const auto add = [&](std::string text) {
            if (!text.empty()) {
                parts.push_back(std::move(text));
            }
        };
        const auto addWith = [&](const char* key, const std::string& name) {
            if (!name.empty()) {
                parts.push_back(common::formatText(key, name));
            }
        };
        if (const auto state = cheats_tools::events::stateOf(event)) {
            add(common::text(std::format("events.state.{}.{}", kindId(event.kind), *state)));
        }
        switch (event.kind) {
            using enum GameEventKind;
        case Hit:
            add(common::formatText("events.damage", static_cast<int>(std::lround(event.amount))));
            addWith("events.by", formText(event.object));
            add(formText(event.form));
            break;
        case ItemMoved:
            add(common::formatText("events.items", event.number, formText(event.form)));
            addWith("events.from", formText(event.object));
            break;
        case Location:
            add(event.form != 0 ? formText(event.form) : common::text("events.noLocation"));
            addWith("events.from", formText(static_cast<std::uint32_t>(event.number)));
            break;
        case QuestStage:
            add(common::formatText("events.stage", event.number));
            break;
        case Effect:
            add(effectText(event));
            addWith("events.by", formText(event.object));
            break;
        case Combat:
        case Furniture:
        case Trigger:
            add(formText(event.object));
            break;
        case Death:
        case Activate:
        case OpenClose:
            addWith("events.by", formText(event.object));
            break;
        case LimbCrippled:
            add(limbText(event.form));
            break;
        case Equip:
        case Line:
        case Package:
        case SpellCast:
            add(formText(event.form));
            break;
        default:
            break;
        }
        std::string text;
        for (const auto& part : parts) {
            text += text.empty() ? part : " · " + part;
        }
        return text;
    }

    /**
     * The events since the frame before, told now, while what they name is still there; only those with the target in them
     * where that is chosen.
     */
    void takeEvents(const std::span<const GameEvent> events)
    {
        const auto target = g_targetOnly ? cheats_tools::areas::target::pickedReference() : nullptr;
        const auto targetId = target ? target->GetFormID() : 0;
        for (const auto& event : events) {
            if (g_targetOnly && (targetId == 0 || (event.subject != targetId && event.object != targetId))) {
                continue;
            }
            g_log.add(event, aboutText(event), detailText(event));
        }
    }

    bool watchesGroupNow(const EventGroup group)
    {
        return std::ranges::contains(g_groups, group);
    }

    void watchGroups()
    {
        GameEventKinds kinds;
        for (const auto group : g_groups) {
            kinds.add(cheats_tools::events::kindsOf(group));
        }
        f4cf::game::watchGameEvents(kinds, takeEvents);
    }

    void turn(const bool on)
    {
        g_on = on;
        if (on) {
            watchGroups();
        } else {
            f4cf::game::stopWatchingGameEvents();
        }
        logger::info("Events: watch {}", on ? "on" : "off");
    }

    /**
     * The time of day an event came at, by the system's clock, to the millisecond.
     */
    std::string clockText(const GameEvent& event, const bool milliseconds)
    {
        using namespace std::chrono;
        // one reading of the two clocks for the session, so an event's text stays as it was
        static const auto s_epoch = system_clock::now() - duration_cast<system_clock::duration>(steady_clock::now().time_since_epoch());
        const auto at = s_epoch + duration_cast<system_clock::duration>(event.time.time_since_epoch());
        const auto time = system_clock::to_time_t(at);
        std::tm local{};
        localtime_s(&local, &time);
        const auto part = duration_cast<std::chrono::milliseconds>(at.time_since_epoch()).count() % 1000;
        const auto text = std::format("{:02}:{:02}:{:02}", local.tm_hour, local.tm_min, local.tm_sec);
        return milliseconds ? std::format("{}.{:03}", text, part) : std::format("{}.{}", text, part / 100);
    }

    /**
     * The groups the query's `groups` names, comma separated, every one for all; one there is none of throws.
     */
    std::vector<EventGroup> groupsArg(const json& args)
    {
        const auto wanted = cheats_tools::tool::textArg(args, "groups", "");
        if (wanted == "all") {
            return { EVENT_GROUPS.begin(), EVENT_GROUPS.end() };
        }
        std::vector<EventGroup> groups;
        for (const auto part : std::views::split(wanted, ',')) {
            const std::string_view id(part);
            if (id.empty()) {
                continue;
            }
            const auto group = cheats_tools::events::groupOf(id);
            if (!group) {
                throw std::invalid_argument(std::format("no group of events {}", id));
            }
            groups.push_back(*group);
        }
        return groups;
    }

    /**
     * Sets what is watched from the query's groups and targetOnly, as the page's switches do.
     */
    void setChoices(const json& args)
    {
        namespace events = cheats_tools::areas::developer::events;
        if (args.contains("groups")) {
            const auto wanted = groupsArg(args);
            for (const auto group : EVENT_GROUPS) {
                events::setWatchesGroup(group, std::ranges::contains(wanted, group));
            }
        }
        if (args.contains("targetOnly")) {
            events::setWatchesTargetOnly(cheats_tools::tool::flagArg(args, "targetOnly"));
        }
        if (cheats_tools::tool::flagArg(args, "clear")) {
            events::clearEvents();
        }
    }

    /**
     * devbench's `events`: what is watched, changed first where the call says so, and the events after `since`, the oldest
     * first, each as the page tells it and with its raw fields.
     */
    json readEvents(const json& args)
    {
        setChoices(args);
        json groups = json::object();
        for (const auto group : EVENT_GROUPS) {
            groups[std::string(cheats_tools::events::groupId(group))] = watchesGroupNow(group);
        }
        const auto since = static_cast<std::uint64_t>(cheats_tools::tool::numberArg(args, "since").value_or(0.0));
        const cheats_tools::search::SearchQuery query(cheats_tools::tool::textArg(args, "query", ""));
        cheats_tools::tool::LimitedList events(args, EventLog::EVENTS_KEPT);
        for (const auto& line : g_log.lines() | std::views::reverse) {
            const auto& event = line.event;
            const auto kind = std::string(kindId(event.kind));
            if (line.number <= since || (!query.empty() && !cheats_tools::search::matches(query, cheats_tools::search::FoldedName(kind + " " + line.about + " " + line.detail)))) {
                continue;
            }
            if (!events.takes()) {
                continue;
            }
            events.add({ { "number", line.number },
                { "kind", kind },
                { "about", line.about },
                { "detail", line.detail },
                { "count", line.count },
                { "time", clockText(event, true) },
                { "subject", std::format("{:08X}", event.subject) },
                { "object", std::format("{:08X}", event.object) },
                { "form", std::format("{:08X}", event.form) },
                { "raw", event.number },
                { "flag", event.flag } });
        }
        return { { "on", g_on },
            { "groups", groups },
            { "targetOnly", g_targetOnly },
            { "last", g_log.last() },
            { "total", events.total() },
            { "events", std::move(events).entries() } };
    }
}

namespace cheats_tools::areas::developer::events
{
    using cheats_tools::events::EventGroup;
    using cheats_tools::events::EventLine;

    /**
     * Registers the watch, a temporary action: while it is on the game's events of the groups chosen go in the list.
     */
    void registerEventsActions(actions::ActionRegistry& registry)
    {
        registry.add(actions::switchAction({ .id = WATCH,
            .turn =
                [](const bool on) {
                    turn(on);
                    return actions::switchResult(common::text(on ? "events.on" : "events.offNow"), on);
                },
            .isOn =
                [] {
                    return g_on;
                } }));
    }

    void addEventsQuery(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "events",
            .summary = "events reads the game's events as they come while run developer.watchEvents is on",
            .description = "the game's events watched, as Developer » Events lists them: on, groups (each whether it is watched: combat, things, items, cells, quests, ai, "
                           "effects, menus), targetOnly, last (the last event's number, to pass as since next time), total (how many match) and events (at most limit, the "
                           "oldest first), each its number, kind, about and detail (as the page tells it), count (how many came in a row told the same), time (the "
                           "system's), and its raw fields: subject, object and form (form IDs, 0 for none), raw (its number) and flag. groups, targetOnly and clear are done first",
            .arguments = { { "since", { { "type", "integer" }, { "description", "events: those after this number, as last answered; 0 or none for every one kept" } } },
                { "query", { { "type", "string" }, { "description", "events: words that each start a word of the kind, about or detail" } } },
                { "limit", { { "type", "integer" }, { "description", "events: the most to list, 50 by default, up to 500" } } },
                { "groups", { { "type", "string" }, { "description", "events: the groups to watch from now on, comma-separated, all for every one" } } },
                { "targetOnly", { { "type", "boolean" }, { "description", "events: true keeps only those with the picked reference in them" } } },
                { "clear", { { "type", "boolean" }, { "description", "events: true empties the list" } } } },
            .handler = readEvents });
    }

    /**
     * On a new game and each save load: the watch off, as every temporary action. The list stays, as the events of a load
     * are among those looked for, and its lines are texts that need nothing of the game before.
     */
    void onEventsSessionLoaded()
    {
        if (g_on) {
            turn(false);
        }
    }

    bool watchesGroup(const EventGroup group)
    {
        return watchesGroupNow(group);
    }

    void setWatchesGroup(const EventGroup group, const bool on)
    {
        if (on == watchesGroupNow(group)) {
            return;
        }
        if (on) {
            g_groups.push_back(group);
        } else {
            std::erase(g_groups, group);
        }
        if (g_on) {
            watchGroups();
        }
    }

    bool watchesTargetOnly()
    {
        return g_targetOnly;
    }

    void setWatchesTargetOnly(const bool on)
    {
        g_targetOnly = on;
    }

    const std::deque<EventLine>& eventLines()
    {
        return g_log.lines();
    }

    void clearEvents()
    {
        g_log.clear();
    }

    std::string timeText(const EventLine& line)
    {
        return clockText(line.event, false);
    }

    /**
     * What the help line says of an event: all of it, which its row may cut short, with its time to the millisecond.
     */
    std::string lineHelp(const EventLine& line)
    {
        return line.detail.empty() ? common::formatText("events.helpShort", clockText(line.event, true), line.about)
                                   : common::formatText("events.help", clockText(line.event, true), line.about, line.detail);
    }
}
