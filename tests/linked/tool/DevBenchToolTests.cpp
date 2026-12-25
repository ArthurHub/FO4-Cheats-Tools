#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <string>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "core/common/Texts.h"
#include "tool/DevBenchTool.h"

using namespace cheats_tools;
using json = nlohmann::json;
using test_panel::drawFrames;
using test_panel::targetAt;

namespace
{
    /**
     * A registry with a switch and an action that takes a count, the panel over them, and the tool with a host that
     * opens while a game is "loaded".
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        tool::DevBenchTool tool{ registry, tracker, panel };
        bool switchOn = false;
        int added = 0;
        bool loaded = true;
        bool open = false;
        f4cf::game::ConsoleLines consoleLines;
        bool capturing = false;
        std::string selected;

        TestSetup()
        {
            test_texts::loadEnglish();
            registry.add({ .id = "test.switch",
                .actionClass = actions::ActionClass::Temporary,
                .params = { { .name = "on", .type = actions::ParamType::Bool } },
                .run =
                    [this](const actions::Params& params) {
                        switchOn = params.getBool("on");
                        return actions::ActionResult::done(switchOn ? "On." : "Off.");
                    },
                .isOn =
                    [this] {
                        return switchOn;
                    },
                .turnOff =
                    [this] {
                        switchOn = false;
                        return actions::ActionResult::done("Off.");
                    } });
            registry.add({ .id = "test.add", .params = { { .name = "count", .type = actions::ParamType::Int, .defaultValue = 1 } }, .run = [this](const actions::Params& params) {
                              added += params.getInt("count");
                              auto result = actions::ActionResult::done("Added.");
                              result.data = { { "added", added } };
                              return result;
                          } });
            panel.setAreas(
                { { .id = "testing", .pages = { { .id = "switches", .rows = { { .actionId = "test.switch" } } }, { .id = "actions", .rows = { { .actionId = "test.add" } } } } } });
            tool.setHost({ .isOpen =
                               [this] {
                                   return open;
                               },
                .isMinimized =
                    [] {
                        return false;
                    },
                .show =
                    [this] {
                        if (loaded && !open) {
                            open = true;
                            panel.reset();
                        }
                        return loaded;
                    },
                .close =
                    [this] {
                        open = false;
                    } });
            tool.setConsole({ .startCapture =
                                  [this] {
                                      capturing = true;
                                      return true;
                                  },
                .isCapturing =
                    [this] {
                        return capturing;
                    },
                .selectedReference =
                    [this] {
                        return selected;
                    },
                .lines = &consoleLines });
        }
    };
}

TEST_CASE("DevBenchTool: actions lists every action with its class, params, page and on")
{
    TestSetup setup;
    setup.switchOn = true;

    const auto list = setup.tool.listActions()["actions"];
    REQUIRE(list.size() == 2);
    CHECK(list[0]["id"] == "test.switch");
    CHECK(list[0]["class"] == "temporary");
    CHECK(list[0]["page"] == "testing.switches");
    CHECK(list[0]["on"] == true);
    CHECK(list[1]["id"] == "test.add");
    CHECK(list[1]["params"][0]["default"] == 1);
    CHECK_FALSE(list[1].contains("on"));
}

TEST_CASE("DevBenchTool: actions has the page of an action that a view draws, with no row of its own")
{
    TestSetup setup;
    setup.panel.setAreas({ { .id = "testing", .pages = { { .id = "view", .viewActions = { "test.add" } } } } });

    const auto list = setup.tool.listActions()["actions"];
    REQUIRE(list.size() == 2);
    CHECK_FALSE(list[0].contains("page"));
    CHECK(list[1]["page"] == "testing.view");
}

TEST_CASE("DevBenchTool: run runs an action with its params, and the panel's help line tells the result")
{
    TestSetup setup;

    const auto answer = setup.tool.run({ { "id", "test.add" }, { "params", { { "count", 3 } } } });
    CHECK(answer["status"] == "done");
    CHECK(answer["message"] == "Added.");
    CHECK(answer["data"]["added"] == 3);
    CHECK(setup.added == 3);

    drawFrames(setup.panel, 2);
    CHECK(setup.panel.helpLine().text().find("Added.") != std::string::npos);
}

TEST_CASE("DevBenchTool: a refused run is a result, and a run without an id throws")
{
    TestSetup setup;

    CHECK(setup.tool.run({ { "id", "test.none" } })["status"] == "refused");
    CHECK(setup.tool.run({ { "id", "test.add" }, { "params", { { "count", "three" } } } })["status"] == "refused");
    CHECK(setup.tool.run({ { "id", "test.add" }, { "params", { { "colour", 1 } } } })["status"] == "refused");
    CHECK_THROWS_AS(setup.tool.run({ { "params", json::object() } }), std::invalid_argument);
    CHECK(setup.added == 0);
}

TEST_CASE("DevBenchTool: reset turns off what is on, and the state follows")
{
    TestSetup setup;
    tool::ToolState unused;
    setup.tool.captureState(unused);
    CHECK_FALSE(unused.inUse);
    setup.tool.run({ { "id", "test.switch" }, { "params", { { "on", true } } } });

    tool::ToolState state;
    setup.tool.captureState(state);
    CHECK(state.on == std::vector<std::string>{ "test.switch" });
    CHECK(state.inUse);
    CHECK(tool::DevBenchTool::stateToJson(state)["inUse"] == true);

    const auto answer = setup.tool.reset();
    CHECK(answer["status"] == "done");
    CHECK(answer["data"]["test.switch"] == true);
    CHECK_FALSE(setup.switchOn);

    tool::ToolState after;
    setup.tool.captureState(after);
    CHECK(after.on.empty());
    const auto stateJson = tool::DevBenchTool::stateToJson(after);
    CHECK(stateJson["lastResult"]["name"] == common::text("frontPage.resetAll"));
    CHECK(stateJson["lastResult"]["status"] == "done");
}

TEST_CASE("DevBenchTool: panel opens, shows a page and a search, and closes")
{
    TestSetup setup;

    CHECK_THROWS_AS(setup.tool.panel({ { "page", "testing.actions" } }), std::runtime_error);

    auto answer = setup.tool.panel({ { "open", true }, { "page", "testing.actions" } });
    CHECK(answer["open"] == true);
    CHECK(answer["page"] == "testing.actions");
    drawFrames(setup.panel, 2);
    CHECK(targetAt("row", "test.add"));

    CHECK(setup.tool.panel({ { "page", "testing" } })["page"] == "testing.switches");
    CHECK(setup.tool.panel({ { "page", "front" } })["page"] == "front");
    CHECK_THROWS_AS(setup.tool.panel({ { "page", "testing.nowhere" } }), std::invalid_argument);

    CHECK(setup.tool.panel({ { "search", "swi" } })["search"] == "swi");
    CHECK(setup.panel.searchQuery() == "swi");

    CHECK(setup.tool.panel({ { "open", false } })["open"] == false);
}

TEST_CASE("DevBenchTool: panel does not open before a game is loaded")
{
    TestSetup setup;
    setup.loaded = false;

    CHECK_THROWS_AS(setup.tool.panel({ { "open", true } }), std::runtime_error);
    CHECK_FALSE(setup.open);
}

TEST_CASE("DevBenchTool: console starts the capture and gives the lines after a number, the game's error lines marked")
{
    TestSetup setup;
    setup.consoleLines.add("GetPos: X >> 2048.00\nGetPos: Y >> 512.00\n");

    const auto all = setup.tool.console(json::object());
    CHECK(setup.capturing);
    CHECK(all["capturing"] == true);
    REQUIRE(all["lines"].size() == 2);
    CHECK(all["lines"][0] == json{ { "n", 1 }, { "text", "GetPos: X >> 2048.00" }, { "error", false } });
    CHECK(all["last"] == 2);

    setup.consoleLines.add("Missing parameter ObjectID.\n");
    const auto after = setup.tool.console({ { "since", all["last"] } });
    REQUIRE(after["lines"].size() == 1);
    CHECK(after["lines"][0]["text"] == "Missing parameter ObjectID.");
    CHECK(after["lines"][0]["error"] == true);
    CHECK_THROWS_AS(setup.tool.console({ { "since", -1 } }), std::invalid_argument);
}

TEST_CASE("DevBenchTool: the state has the console: capturing, its last line and the selected reference")
{
    TestSetup setup;
    setup.consoleLines.add("a\nb\n");
    setup.capturing = true;
    setup.selected = "Piper (0x0002F1F4)";

    tool::ToolState state;
    setup.tool.captureState(state);
    const auto console = tool::DevBenchTool::stateToJson(state)["console"];
    CHECK(console == json{ { "capturing", true }, { "lastLine", 2 }, { "selected", "Piper (0x0002F1F4)" } });
}

TEST_CASE("DevBenchTool: the state has the confirmation while it is open")
{
    TestSetup setup;
    setup.panel.ask("test.add", {});

    tool::ToolState state;
    setup.tool.captureState(state);
    const auto asked = tool::DevBenchTool::stateToJson(state)["confirmation"];
    CHECK(asked == json{ { "action", "test.add" } });

    setup.panel.dropConfirmation();
    tool::ToolState after;
    setup.tool.captureState(after);
    CHECK(tool::DevBenchTool::stateToJson(after)["confirmation"].is_null());
}

TEST_CASE("DevBenchTool: the state has the recent runs, with their parameters and results")
{
    TestSetup setup;
    setup.registry.add({ .id = "test.give",
        .actionClass = actions::ActionClass::Persistent,
        .params = { { .name = "count", .type = actions::ParamType::Int, .defaultValue = 1 } },
        .run = [](const actions::Params&) {
            return actions::ActionResult::done("Given.");
        } });

    tool::ToolState before;
    setup.tool.captureState(before);
    CHECK(tool::DevBenchTool::stateToJson(before)["recent"].empty());

    setup.tool.run({ { "id", "test.give" }, { "params", { { "count", 5 } } } });
    tool::ToolState state;
    setup.tool.captureState(state);
    const auto recent = tool::DevBenchTool::stateToJson(state)["recent"];
    REQUIRE(recent.size() == 1);
    const auto& last = recent[0];
    CHECK(last["action"] == "test.give");
    CHECK(last["params"]["count"] == 5);
    CHECK(last["result"]["status"] == "done");
    CHECK(last["result"]["message"] == "Given.");
}

TEST_CASE("DevBenchTool: an area's queries come in the order added, their clauses in the tool's description")
{
    TestSetup setup;

    setup.tool.addQuery({ .name = "first", .summary = "first reads one thing", .description = "the first" });
    setup.tool.addQuery({ .name = "quiet", .description = "no clause of its own" });
    setup.tool.addQuery({ .name = "second", .summary = "second reads another", .description = "the second" });

    CHECK(setup.tool.queryNames() == std::vector<std::string>{ "first", "quiet", "second" });
    const auto description = setup.tool.description();
    CHECK(description.ends_with("through its targets. first reads one thing; second reads another"));
}
