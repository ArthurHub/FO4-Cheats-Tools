#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/developer/CheckpointsView.h"
#include "areas/developer/SavesView.h"
#include "areas/developer/SessionActions.h"
#include "core/game/SaveNames.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::developer::SavesView;
using session::Checkpoint;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";
    constexpr std::string_view BUTTON = "button";

    /**
     * The panel on its front page with the Saves of a file and a saves folder kept in memory, for the character
     * 8B197FC5, and Developer » Checkpoints to open; the save action changes them as the mod's does, and a Load is
     * recorded with its save.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::string playerId = "8B197FC5";
        std::vector<Checkpoint> file{
            { .name = "Lighting test", .playerId = "8B197FC5", .place = "Sanctuary Hills", .gameTime = "2287-10-22T08:00", .saved = "2026-12-05T20:10:00" },
            { .name = "Combat test", .playerId = "8B197FC5", .place = "Corvega Assembly Plant", .gameTime = "2287-10-23T21:14", .saved = "2026-12-06T09:41:00" },
            { .name = "Other character", .playerId = "26BDD57B", .place = "Diamond City", .saved = "2026-12-07T10:00:00" },
            { .name = "Deleted", .playerId = "8B197FC5", .place = "Concord", .saved = "2026-12-07T11:00:00" }
        };
        std::vector<std::string> saves{ "Combat test (_8B197FC5)", "Lighting test (_8B197FC5)", "Other character (_26BDD57B)" };
        std::vector<std::string> loaded;
        std::shared_ptr<SavesView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            registry.add({ .id = areas::developer::SAVE,
                .actionClass = actions::ActionClass::Persistent,
                .params = { { .name = "name", .type = actions::ParamType::String, .defaultValue = actions::Value(std::string()) } },
                .run = [this](const actions::Params& params) {
                    const auto given = params.getString("name");
                    const auto name = given.empty() ? std::string("Here") : given;
                    file.push_back({ .name = name, .playerId = playerId, .place = "Here", .saved = "2026-12-08T12:00:00" });
                    saves.push_back(f4cf::game::saveFileName(name, playerId));
                    return actions::ActionResult::done("Saved.");
                } });
            registry.add({ .id = areas::developer::LOAD,
                .actionClass = actions::ActionClass::Destructive,
                .params = { { .name = "save", .type = actions::ParamType::String } },
                .run =
                    [this](const actions::Params& params) {
                        loaded.push_back(params.getString("save"));
                        return actions::ActionResult::done("Loading.");
                    },
                .favorite = false,
                .ask = false });
            const areas::developer::CheckpointsHost host{ .read =
                                                              [this] {
                                                                  return session::CheckpointsRead{ .checkpoints = file };
                                                              },
                .playerId =
                    [this] {
                        return playerId;
                    },
                .saves =
                    [this] {
                        return saves;
                    },
                .run =
                    [this](const std::string& id, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                        panel.runRow(id, params, std::move(onResult));
                    } };
            view = std::make_shared<SavesView>(host, [this] {
                panel.openPageById("developer", "checkpoints");
            });
            panel.addFrontPageView(view);
            panel.setAreas({ { .id = "developer", .pages = { { .id = "console" }, { .id = "checkpoints", .view = std::make_shared<areas::developer::CheckpointsView>(host) } } } });
            panel.openFrontPage();
            drawFrames(panel, 2);
        }

        /**
         * A press in the middle of a row's main button, in the value's place before the slot.
         */
        void pressMain(const std::string_view key)
        {
            for (const auto& target : controls::targets().targets()) {
                if (target.kind == ROW && target.key == key) {
                    const controls::SliderLayout layout;
                    const ImVec2 at(target.rect.Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, target.rect.GetCenter().y);
                    for (const bool pressed : { false, false, true, false, false }) {
                        test_panel::drawFrame(panel, at, pressed);
                    }
                    return;
                }
            }
            FAIL("no row " << key);
        }
    };
}

TEST_CASE("SavesView: the front page's Saves, Save here, the character's newest checkpoint with Load, and Every checkpoint")
{
    TestSetup setup;

    REQUIRE(setup.view->newest());
    CHECK(setup.view->newest()->name == "Combat test");
    CHECK(targetAt(ROW, "checkpoints.here"));
    CHECK(targetAt(ROW, "checkpoint:Combat test (_8B197FC5)"));
    CHECK_FALSE(targetAt(ROW, "checkpoint:Lighting test (_8B197FC5)"));
    CHECK_FALSE(targetAt(BUTTON, "checkpoint:Combat test (_8B197FC5)/Delete"));
    CHECK(targetAt(ROW, "frontPage.everyCheckpoint"));
}

TEST_CASE("SavesView: Load runs at once with the newest checkpoint's save, and the help line says where and when it was made")
{
    TestSetup setup;

    pointAt(setup.panel, ROW, "checkpoint:Combat test (_8B197FC5)");
    CHECK(setup.panel.helpLine().text().find("Combat test: Corvega Assembly Plant, 21:14 in game; saved 6 December") != std::string::npos);

    setup.pressMain("checkpoint:Combat test (_8B197FC5)");
    CHECK(setup.loaded == std::vector<std::string>{ "Combat test (_8B197FC5)" });
    CHECK_FALSE(setup.panel.confirmation());
}

TEST_CASE("SavesView: Every checkpoint's Open shows the Checkpoints page")
{
    TestSetup setup;

    setup.pressMain("frontPage.everyCheckpoint");
    drawFrames(setup.panel, 2);
    CHECK_FALSE(setup.panel.selection().isFrontPage());
    CHECK(setup.panel.selection().page == 1);
}

TEST_CASE("SavesView: a save made here is the newest one shown")
{
    TestSetup setup;

    pressTarget(setup.panel, BUTTON, "checkpoints.here/Save");
    drawFrames(setup.panel, 2);
    REQUIRE(setup.view->newest());
    CHECK(setup.view->newest()->name == "Here");
}

TEST_CASE("SavesView: with no checkpoint, Save here alone and where the saves are listed")
{
    TestSetup setup;
    setup.playerId = "11111111";
    setup.panel.openPageById("developer", "checkpoints");
    setup.panel.openFrontPage();
    drawFrames(setup.panel, 2);

    CHECK_FALSE(setup.view->newest());
    CHECK(targetAt(ROW, "checkpoints.here"));
    CHECK_FALSE(targetAt(ROW, "frontPage.everyCheckpoint"));
}
