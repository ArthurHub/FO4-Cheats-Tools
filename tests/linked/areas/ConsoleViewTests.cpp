#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/developer/console/CommandLine.h"
#include "areas/developer/console/ConsoleActions.h"
#include "areas/developer/console/ConsoleView.h"
#include "core/common/Texts.h"

using namespace cheats_tools;
using areas::developer::console::CommandTable;
using areas::developer::console::ConsoleView;
using areas::developer::console::Offer;
using areas::developer::console::OfferKind;
using areas::developer::console::ParamKind;
using test_panel::drawFrames;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view BUTTON = "button";

    /**
     * A few of the game's commands, as its tables give them.
     */
    CommandTable testCommands()
    {
        return CommandTable({ { .name = "ToggleGodMode", .shortName = "TGM", .help = "Toggle God mode", .console = true },
            { .name = "ToggleGrass", .shortName = "TG", .help = "Toggle grass display.", .console = true },
            { .name = "CenterOnCell", .shortName = "COC", .params = { { .name = "String", .type = 0, .optional = true } }, .console = true },
            { .name = "SetPos", .params = { { .name = "Axis", .type = 8 }, { .name = "Float", .type = 2 } }, .referenceFunction = true },
            { .name = "Kill", .referenceFunction = true } });
    }

    /**
     * The panel with Developer » Console only, its view over a console that echoes each command and refuses "bad", and a
     * few of the game's commands.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        f4cf::game::ConsoleLines lines;
        std::vector<std::string> ran;
        std::vector<std::string> kept;
        CommandTable commands = testCommands();
        int tableReads = 0;
        // whether the game's forms are read, as the view asks each frame the line is edited, and how often it asked
        bool formsReady = true;
        int formsReadCalls = 0;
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
                        const auto command = std::get<std::string>(params.at("command"));
                        if (actionId == areas::developer::console::KEEP_SHORTCUT) {
                            kept.push_back(command);
                            onResult(actions::ActionResult::done("Kept " + command + "."));
                            return;
                        }
                        CHECK(actionId == areas::developer::console::RUN_COMMAND);
                        if (command == "bad") {
                            onResult(actions::ActionResult::refused("Not run: refused."));
                            return;
                        }
                        ran.push_back(command);
                        // its echo and its restatement, as Fallout 4 VR prints them
                        lines.add(command + "\nCommand: " + command + "\n");
                        onResult(actions::ActionResult::done("Ran " + command + "."));
                    },
                .lines = &lines,
                .commands = [this]() -> const CommandTable& {
                    ++tableReads;
                    return commands;
                },
                .endSearch =
                    [this] {
                        panel.setSearchQuery({});
                    },
                // one cell, QASmoke, once the forms are read
                .forms =
                    [this](const ParamKind kind, const std::string_view typed) {
                        std::vector<Offer> offers;
                        if (formsReady && kind == ParamKind::Cell && std::string_view("qasmoke").starts_with(areas::developer::console::foldCommandText(typed))) {
                            offers.push_back({ .kind = OfferKind::Form, .text = "QASmoke", .name = "Tunnels", .editorId = "QASmoke", .plugin = "Fallout4.esm" });
                        }
                        return offers;
                    },
                .formsRead =
                    [this] {
                        ++formsReadCalls;
                        return formsReady;
                    } });
            panel.setAreas({ { .id = "developer", .pages = { { .id = "console", .view = view } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        /**
         * Text typed on the keyboard into the edited command line, in one frame, and the frame its offers are found in.
         */
        void type(const char* text)
        {
            ImGui::GetIO().AddInputCharactersUTF8(text);
            drawFrames(panel, 2);
        }

        /**
         * A key pressed and let go of on a physical keyboard, with Ctrl held where asked, and the frame after.
         */
        void pressKey(const ImGuiKey key, const bool ctrl = false)
        {
            auto& io = ImGui::GetIO();
            io.AddKeyEvent(ImGuiMod_Ctrl, ctrl);
            io.AddKeyEvent(key, true);
            drawFrames(panel, 1);
            io.AddKeyEvent(key, false);
            io.AddKeyEvent(ImGuiMod_Ctrl, false);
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

TEST_CASE("ConsoleView: a press on the command line edits it, with the usage line's hint and every command in the output's place")
{
    TestSetup setup;
    for (const auto* command : { "tgm", "coc qasmoke" }) {
        setup.view->setCommandLine(command);
        setup.view->runCommandLine();
    }
    pressTarget(setup.panel, "row", "console.commandLine");
    drawFrames(setup.panel, 1);

    REQUIRE(setup.view->commandLineEdited());
    const auto& offers = setup.view->offers();
    REQUIRE(offers.size() == 2 + setup.commands.commands().size());
    CHECK(offers[0].kind == OfferKind::Recent);
    CHECK(offers[0].text == "coc qasmoke");
    CHECK(offers[1].text == "tgm");
    CHECK(offers[2].text == "CenterOnCell");
    CHECK(setup.view->usageShown().empty());
    CHECK(targetAt("row", "offer:coc qasmoke"));
    CHECK(targetAt("row", "offer:Kill"));
}

TEST_CASE("ConsoleView: typing offers what the name finds, and a press on one puts it on the line with the field still edited")
{
    TestSetup setup;
    pressTarget(setup.panel, "row", "console.commandLine");
    setup.type("tg");
    CHECK(setup.view->commandLine() == "tg");
    REQUIRE(setup.view->offers().size() == 2);
    CHECK(setup.view->offers()[0].text == "ToggleGrass");
    CHECK(setup.view->usageShown() == "ToggleGrass");

    pressTarget(setup.panel, "row", "offer:ToggleGodMode");
    CHECK(setup.view->commandLine() == "ToggleGodMode ");
    CHECK(setup.view->commandLineEdited());
    CHECK(ImGui::GetActiveID() != 0);
    setup.type("1");
    CHECK(setup.view->commandLine() == "ToggleGodMode 1");
    CHECK(setup.view->offers().empty());
    CHECK(setup.view->usageShown() == "ToggleGodMode");
}

TEST_CASE("ConsoleView: after player. the reference functions come first, and a press keeps the reference")
{
    TestSetup setup;
    setup.view->editCommandLine("player.");
    drawFrames(setup.panel, 3);
    REQUIRE(setup.view->commandLineEdited());
    REQUIRE(setup.view->offers().size() == setup.commands.commands().size());
    CHECK(setup.view->offers()[0].text == "Kill");
    CHECK(setup.view->offers()[1].text == "SetPos");

    pressTarget(setup.panel, "row", "offer:SetPos");
    CHECK(setup.view->commandLine() == "player.SetPos ");
    CHECK(setup.view->commandLineEdited());
}

TEST_CASE("ConsoleView: a parameter typed shows its command's usage over the output, and a name the game lacks says so")
{
    TestSetup setup;
    setup.view->editCommandLine("player.setpos z 1");
    drawFrames(setup.panel, 3);
    REQUIRE(setup.view->commandLineEdited());
    CHECK(setup.view->offers().empty());
    CHECK(setup.view->usageShown() == "SetPos");

    setup.view->editCommandLine("tgmx");
    drawFrames(setup.panel, 2);
    CHECK(setup.view->commandLineEdited());
    CHECK(setup.view->offers().empty());
    CHECK(setup.view->usageShown() == "tgmx");

    // a press on the output beside the field ends the edit, as beside any field: three rows above the shortcuts' heading
    const auto heading = targetAt("row", "console.shortcuts");
    REQUIRE(heading);
    const ImVec2 output(heading->x, heading->y - ui::look().controlHeight * 3.0f);
    for (const bool pressed : { false, true, false, false }) {
        test_panel::drawFrame(setup.panel, output, pressed);
    }
    CHECK_FALSE(setup.view->commandLineEdited());
}

TEST_CASE("ConsoleView: the game's error lines are in the error color under their command, its echo and restatement never are")
{
    TestSetup setup;
    setup.view->setCommandLine("player.setav invalid 1");
    setup.view->runCommandLine();
    setup.lines.add("Item 'invalid' not found for parameter Actor Value.\nCompiled script not saved!\nGod Mode ON\n");
    drawFrames(setup.panel, 1);

    const auto& output = setup.view->output();
    REQUIRE(output.size() == 5);
    CHECK(output[0].echo);
    CHECK_FALSE(output[0].error);
    CHECK(output[1].text == "Command: player.setav invalid 1");
    CHECK_FALSE(output[1].error);
    CHECK(output[2].error);
    CHECK(output[3].error);
    CHECK_FALSE(output[4].error);
}

TEST_CASE("ConsoleView: Keep keeps the line, or on an empty line the last command run, and is disabled with neither")
{
    TestSetup setup;
    const auto keep = common::text("console.keep");
    REQUIRE(targetAt(BUTTON, keep));
    pressTarget(setup.panel, BUTTON, keep);
    CHECK(setup.kept.empty());
    CHECK(setup.view->keepTarget().empty());

    setup.view->setCommandLine("  player.additem f 1000 ");
    drawFrames(setup.panel, 1);
    pressTarget(setup.panel, BUTTON, keep);
    CHECK(setup.kept == std::vector<std::string>{ "player.additem f 1000" });

    setup.view->setCommandLine("tgm");
    setup.view->runCommandLine();
    drawFrames(setup.panel, 1);
    CHECK(setup.view->commandLine().empty());
    CHECK(setup.view->keepTarget() == "tgm");
    pressTarget(setup.panel, BUTTON, keep);
    CHECK(setup.kept == std::vector<std::string>{ "player.additem f 1000", "tgm" });
}

TEST_CASE("ConsoleView: Tab takes the first offer, or the one Ctrl+Up and Ctrl+Down selected, and the line stays edited")
{
    TestSetup setup;
    pressTarget(setup.panel, "row", "console.commandLine");
    setup.type("tg");
    REQUIRE(setup.view->offers().size() == 2);
    CHECK_FALSE(setup.view->offerSelected());

    setup.pressKey(ImGuiKey_Tab);
    CHECK(setup.view->commandLine() == "ToggleGrass ");
    CHECK(setup.view->commandLineEdited());

    setup.view->editCommandLine("tg");
    drawFrames(setup.panel, 2);
    setup.pressKey(ImGuiKey_DownArrow, true);
    CHECK(setup.view->offerSelected() == 0);
    setup.pressKey(ImGuiKey_DownArrow, true);
    setup.pressKey(ImGuiKey_DownArrow, true);
    CHECK(setup.view->offerSelected() == 1);
    CHECK(setup.view->usageShown() == "ToggleGodMode");
    setup.pressKey(ImGuiKey_UpArrow, true);
    CHECK(setup.view->offerSelected() == 0);
    setup.pressKey(ImGuiKey_DownArrow, true);
    setup.pressKey(ImGuiKey_Tab);
    CHECK(setup.view->commandLine() == "ToggleGodMode ");
    CHECK(setup.view->commandLineEdited());
    CHECK_FALSE(setup.view->offerSelected());
}

TEST_CASE("ConsoleView: Up and Down step the history while the line is edited, Down and Later past the newest giving back the line typed")
{
    TestSetup setup;
    for (const auto* command : { "tgm", "tcl" }) {
        setup.view->setCommandLine(command);
        setup.view->runCommandLine();
    }
    pressTarget(setup.panel, "row", "console.commandLine");
    setup.type("coc");
    setup.pressKey(ImGuiKey_UpArrow);
    CHECK(setup.view->commandLine() == "tcl");
    setup.pressKey(ImGuiKey_UpArrow);
    CHECK(setup.view->commandLine() == "tgm");
    setup.pressKey(ImGuiKey_DownArrow);
    CHECK(setup.view->commandLine() == "tcl");
    setup.pressKey(ImGuiKey_DownArrow);
    CHECK(setup.view->commandLine() == "coc");
    CHECK(setup.view->commandLineEdited());

    // the buttons the same, the line not edited
    setup.view->setCommandLine("player.");
    drawFrames(setup.panel, 1);
    pressTarget(setup.panel, BUTTON, common::text("console.earlier"));
    CHECK(setup.view->commandLine() == "tcl");
    pressTarget(setup.panel, BUTTON, common::text("console.later"));
    CHECK(setup.view->commandLine() == "player.");
}

TEST_CASE("ConsoleView: the panel's search finds the game's commands, and a press on one puts it on the line and ends the search")
{
    TestSetup setup;
    CHECK(setup.tableReads == 0);

    setup.panel.setSearchQuery("god");
    drawFrames(setup.panel, 2);
    CHECK(setup.tableReads > 0);
    REQUIRE(setup.view->found().size() == 1);
    CHECK(setup.view->found()[0].command->name == "ToggleGodMode");
    REQUIRE(targetAt("row", "found:ToggleGodMode"));

    pressTarget(setup.panel, "row", "found:ToggleGodMode");
    drawFrames(setup.panel, 2);
    CHECK(setup.panel.searchQuery().empty());
    CHECK(setup.view->found().empty());
    CHECK(setup.view->commandLine() == "ToggleGodMode ");
    CHECK(setup.view->commandLineEdited());

    // a query no command holds finds none, and the page is its own
    setup.panel.setSearchQuery("zzqx");
    drawFrames(setup.panel, 2);
    CHECK(setup.view->found().empty());
}

TEST_CASE("ConsoleView: the found command the ray was on goes with the matches, as a press or a new query changes them")
{
    TestSetup setup;
    setup.panel.setSearchQuery("toggle");
    drawFrames(setup.panel, 2);
    REQUIRE(setup.view->found().size() == 2);

    // the ray on the second, then a query that finds one: no place past the matches is kept
    const auto second = targetAt("row", "found:ToggleGrass");
    REQUIRE(second);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *second);
    }
    REQUIRE(setup.view->foundPointed() == 1);
    setup.panel.setSearchQuery("god");
    test_panel::drawFrame(setup.panel, test_panel::POINTER_AWAY);
    CHECK(setup.view->found().size() == 1);
    CHECK_FALSE(setup.view->foundPointed());

    // a press on a match: the matches go, and so does the place the ray was on
    const auto god = targetAt("row", "found:ToggleGodMode");
    REQUIRE(god);
    // the frame of the release takes the press, before the panel's next search
    for (const bool pressed : { false, false, true, false }) {
        test_panel::drawFrame(setup.panel, *god, pressed);
    }
    CHECK(setup.view->found().empty());
    CHECK_FALSE(setup.view->foundPointed());
}

TEST_CASE("ConsoleView: a parameter's forms show once the game's are read, the line's first edit asking for them, and a press puts one on the line")
{
    TestSetup setup;
    setup.formsReady = false;
    CHECK(setup.formsReadCalls == 0);
    setup.view->editCommandLine("coc qas");
    drawFrames(setup.panel, 3);
    REQUIRE(setup.view->commandLineEdited());
    CHECK(setup.formsReadCalls > 0);
    CHECK(setup.view->offers().empty());
    CHECK(setup.view->usageShown() == "CenterOnCell");

    // read: the line, unchanged, looks again and finds them
    setup.formsReady = true;
    drawFrames(setup.panel, 2);
    REQUIRE(setup.view->offers().size() == 1);
    CHECK(setup.view->offers()[0].kind == OfferKind::Form);
    CHECK(setup.view->usageShown() == "CenterOnCell");

    pressTarget(setup.panel, "row", "offer:QASmoke");
    CHECK(setup.view->commandLine() == "coc QASmoke ");
    CHECK(setup.view->commandLineEdited());
    CHECK(setup.view->offers().empty());
}
