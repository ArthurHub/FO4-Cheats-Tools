#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/developer/events/EventsActions.h"
#include "areas/developer/events/EventsView.h"
#include "core/common/Texts.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using cheats_tools::events::EventGroup;
using cheats_tools::events::EventLog;
using cheats_tools::events::GameEventKind;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    /**
     * The panel with Developer » Events only, over a log the test fills; each run is kept.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        bool on = false;
        std::set<EventGroup> groups{ EventGroup::Combat, EventGroup::Cells };
        EventLog log;
        std::vector<std::pair<std::string, actions::ParamValues>> runs;
        std::shared_ptr<areas::developer::events::EventsView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<areas::developer::events::EventsView>(areas::developer::events::EventsHost{ .on =
                                                                                                                    [this] {
                                                                                                                        return on;
                                                                                                                    },
                .watches =
                    [this](const EventGroup group) {
                        return groups.contains(group);
                    },
                .setWatches =
                    [this](const EventGroup group, const bool watched) {
                        watched ? (void)groups.insert(group) : (void)groups.erase(group);
                    },
                .targetOnly =
                    [] {
                        return false;
                    },
                .lines = [this]() -> const auto& {
                    return log.lines();
                },
                .timeText =
                    [](const auto&) {
                        return std::string("21:26:41.8");
                    },
                .lineHelp =
                    [](const auto& line) {
                        return line.about;
                    },
                .clear =
                    [this] {
                        log.clear();
                    },
                .run =
                    [this](const std::string& action, const actions::ParamValues& params, ui::RowResultHandler) {
                        runs.emplace_back(action, params);
                    } });
            panel.setAreas({ { .id = "developer", .pages = { { .id = "console" }, { .id = "events", .view = view } } } });
            panel.openPage(0, 1);
            drawFrames(panel, 2);
        }
    };
}

TEST_CASE("Events page: the switch runs the watch, and Clear empties the list, off while it is empty")
{
    TestSetup setup;
    pressTarget(setup.panel, "row", areas::developer::events::WATCH);
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].first == areas::developer::events::WATCH);
    CHECK(setup.runs[0].second == actions::ParamValues{ { actions::ON_PARAM, true } });

    setup.log.add({ .kind = GameEventKind::Death, .flag = true }, "Raider", "dead");
    drawFrames(setup.panel, 2);
    for (const auto& target : ui::controls::targets().targets()) {
        if (target.kind == "row" && target.key == "events.clear") {
            const ImVec2 at(target.rect.Max.x - ui::slotWidth() - 20.0f, target.rect.GetCenter().y);
            for (const bool pressed : { false, false, true, false, false }) {
                test_panel::drawFrame(setup.panel, at, pressed);
            }
            break;
        }
    }
    CHECK(setup.log.lines().empty());
}

TEST_CASE("Events page: what to watch is folded at first, and a group's switch changes it")
{
    TestSetup setup;
    CHECK_FALSE(targetAt("row", "events.group.ai"));
    pressTarget(setup.panel, "row", "section:events");
    drawFrames(setup.panel, 2);
    REQUIRE(targetAt("row", "events.group.ai"));
    pressTarget(setup.panel, "row", "events.group.things");
    CHECK(setup.groups.contains(EventGroup::Things));
}

TEST_CASE("Events page: the search counts the events it finds, by their kind too")
{
    TestSetup setup;
    setup.log.add({ .kind = GameEventKind::Death }, "Raider 0001D808", "dead");
    setup.log.add({ .kind = GameEventKind::CellAttach }, "Museum of Freedom", "attached");
    const auto count = [&](const char* query) {
        return setup.view->search(search::SearchQuery(query));
    };
    CHECK(count("raider") == 1);
    CHECK(count("death") == 1);
    CHECK(count("cell attached") == 1);
    CHECK(count("nothing") == 0);
}

TEST_CASE("Events page: every kind, group and state has its text")
{
    test_texts::loadEnglish();
    const auto& texts = common::Texts::get();
    for (const auto group : cheats_tools::events::EVENT_GROUPS) {
        const auto key = "events.group." + std::string(cheats_tools::events::groupId(group));
        CHECK(texts.has(key));
        CHECK(texts.has(key + ".help"));
    }
    for (std::size_t place = 0; place < f4cf::game::GAME_EVENT_KINDS; ++place) {
        const auto kind = static_cast<GameEventKind>(place);
        const auto id = std::string(cheats_tools::events::kindId(kind));
        CHECK(texts.has("events.kind." + id));
        for (int state = 0; state < cheats_tools::events::statesOf(kind); ++state) {
            CHECK(texts.has("events.state." + id + "." + std::to_string(state)));
        }
    }
}
