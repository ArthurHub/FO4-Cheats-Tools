#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/developer/console/ConsoleActions.h"
#include "areas/developer/console/ConsoleView.h"
#include "core/common/Texts.h"

using namespace cheats_tools;
using areas::developer::console::ConsoleView;
using test_panel::drawFrames;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view BUTTON = "button";

    /**
     * The panel with Developer » Console only, its view over a console that echoes each command and refuses "bad".
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        f4cf::game::ConsoleLines lines;
        std::vector<std::string> ran;
        std::shared_ptr<ConsoleView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<ConsoleView>(areas::developer::console::ConsoleViewHost{ .startCapture =
                                                                                                 [] {
                                                                                                     return true;
                                                                                                 },
                .selectedReference =
                    [] {
                        return std::string("Piper (0x0002F1F4)");
                    },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        CHECK(actionId == areas::developer::console::RUN_COMMAND);
                        const auto command = std::get<std::string>(params.at("command"));
                        if (command == "bad") {
                            onResult(actions::ActionResult::refused("Not run: refused."));
                            return;
                        }
                        ran.push_back(command);
                        lines.add(command + "\n");
                        onResult(actions::ActionResult::done("Ran " + command + "."));
                    },
                .lines = &lines });
            panel.setAreas({ { .id = "developer", .pages = { { .id = "console", .view = view } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }
    };
}

TEST_CASE("ConsoleView: the page has its command line and its buttons")
{
    TestSetup setup;

    CHECK(targetAt("row", "console.commandLine"));
    CHECK(targetAt(BUTTON, common::text("console.earlier")));
    CHECK(targetAt(BUTTON, common::text("console.later")));
    CHECK(targetAt(BUTTON, common::text("console.run")));
}

TEST_CASE("ConsoleView: Run runs the command line, keeps it in the history and empties the line")
{
    TestSetup setup;
    setup.view->setCommandLine("tgm");
    drawFrames(setup.panel, 1);

    pressTarget(setup.panel, BUTTON, common::text("console.run"));
    CHECK(setup.ran == std::vector<std::string>{ "tgm" });
    CHECK(setup.view->commandLine().empty());
    CHECK(setup.view->history().commands() == std::vector<std::string>{ "tgm" });
}

TEST_CASE("ConsoleView: Earlier and Later recall the history")
{
    TestSetup setup;
    for (const auto* command : { "tgm", "tcl" }) {
        setup.view->setCommandLine(command);
        setup.view->runCommandLine();
    }
    drawFrames(setup.panel, 1);

    pressTarget(setup.panel, BUTTON, common::text("console.earlier"));
    CHECK(setup.view->commandLine() == "tcl");
    pressTarget(setup.panel, BUTTON, common::text("console.earlier"));
    CHECK(setup.view->commandLine() == "tgm");
    pressTarget(setup.panel, BUTTON, common::text("console.later"));
    CHECK(setup.view->commandLine() == "tcl");
}

TEST_CASE("ConsoleView: a refused command is not run, and is still kept in the history")
{
    TestSetup setup;
    setup.view->setCommandLine("bad");
    setup.view->runCommandLine();

    CHECK(setup.ran.empty());
    CHECK(setup.view->history().commands() == std::vector<std::string>{ "bad" });
    CHECK(setup.view->following());
}

TEST_CASE("ConsoleView: the shortcuts start folded with their count, and a press on a row of theirs runs its commands")
{
    TestSetup setup;
    const auto file = std::filesystem::temp_directory_path() / "CheatsToolsFO4VR_ConsoleViewTests_shortcuts.toml";
    std::ofstream(file) << "[[shortcut]]\nname = \"Setup\"\ncommands = [\"tgm\", \"tcl\"]\n";
    auto host = areas::developer::console::ConsoleViewHost{ .startCapture =
                                                                [] {
                                                                    return true;
                                                                },
        .selectedReference =
            [] {
                return std::string();
            },
        .run =
            [&setup](const std::string&, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                setup.ran.push_back(std::get<std::string>(params.at("command")));
                onResult(actions::ActionResult::done("Ran."));
            },
        .lines = &setup.lines,
        .shortcutsFile = file };
    setup.view = std::make_shared<ConsoleView>(std::move(host));
    setup.panel.setAreas({ { .id = "developer", .pages = { { .id = "console", .view = setup.view } } } });
    drawFrames(setup.panel, 2);

    CHECK(setup.view->shortcutsFolded());
    CHECK_FALSE(targetAt("row", "shortcut:Setup"));

    pressTarget(setup.panel, "row", "console.shortcuts");
    drawFrames(setup.panel, 1);
    CHECK_FALSE(setup.view->shortcutsFolded());
    pressTarget(setup.panel, "row", "shortcut:Setup");
    CHECK(setup.ran == std::vector<std::string>{ "tgm\ntcl" });
    CHECK(setup.view->history().commands().empty());

    // a press on the row's favorite star, in the slot at its right, runs nothing
    setup.ran.clear();
    const auto row = std::ranges::find_if(controls::targets().targets(), [](const auto& target) {
        return target.kind == "row" && target.key == "shortcut:Setup";
    });
    REQUIRE(row != controls::targets().targets().end());
    const ImVec2 star(row->rect.Max.x - ui::look().controlHeight * 0.5f, row->rect.GetCenter().y);
    for (const bool pressed : { false, false, true, false, false }) {
        test_panel::drawFrame(setup.panel, star, pressed);
    }
    CHECK(setup.ran.empty());
    std::filesystem::remove(file);
}
