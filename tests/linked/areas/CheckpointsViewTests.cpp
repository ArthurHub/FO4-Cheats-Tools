#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/developer/CheckpointsView.h"
#include "areas/developer/SessionActions.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::developer::CheckpointsView;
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
     * The panel with Developer » Checkpoints only, over a file and a saves folder kept in memory, which the registry's
     * save action changes as the mod's does, for the character 8B197FC5; a Load recorded with its save.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::string playerId = "8B197FC5";
        bool survival = false;
        std::vector<Checkpoint> file{
            { .name = "Combat test", .playerId = "8B197FC5", .place = "Corvega Assembly Plant", .gameTime = "2287-10-23T21:14", .saved = "2026-12-06T09:41:00" },
            { .name = "Lighting test", .playerId = "8B197FC5", .place = "Sanctuary Hills", .gameTime = "2287-10-22T08:00", .saved = "2026-12-05T20:10:00" },
            { .name = "Other character", .playerId = "26BDD57B", .place = "Diamond City", .saved = "2026-12-07T10:00:00" },
            { .name = "New game", .place = "Vault 111", .saved = "2026-11-28T09:41:00" },
            { .name = "Deleted", .playerId = "8B197FC5", .place = "Concord", .saved = "2026-12-07T11:00:00" }
        };
        std::vector<std::string> saves{ "Combat test (_8B197FC5)", "Lighting test (_8B197FC5)", "Other character (_26BDD57B)", "New game" };
        std::vector<std::string> loaded;
        std::shared_ptr<CheckpointsView> view;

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
                    saves.push_back(session::saveFileName(name, playerId));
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
            registry.add({ .id = areas::developer::DELETE_CHECKPOINT,
                .actionClass = actions::ActionClass::Destructive,
                .params = { { .name = "save", .type = actions::ParamType::String } },
                .run =
                    [this](const actions::Params& params) {
                        std::erase(saves, params.getString("save"));
                        session::forgetCheckpoint(file, params.getString("save"));
                        return actions::ActionResult::done("Deleted.");
                    },
                .favorite = false,
                .rerun = false });
            view = std::make_shared<CheckpointsView>(areas::developer::CheckpointsHost{ .read =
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
                .saveBlocked =
                    [this] {
                        return survival;
                    },
                .run =
                    [this](const std::string& id, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                        panel.runRow(id, params, std::move(onResult));
                    } });
            panel.setAreas({ { .id = "developer", .pages = { { .id = "console" }, { .id = "checkpoints", .view = view } } } });
            panel.openPage(0, 1);
            drawFrames(panel, 2);
        }

        /**
         * A press in the middle of a row's Load button, in the value's place before the slot.
         */
        void pressLoad(const std::string_view key)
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

        /**
         * The names of the checkpoints the list shows, in its order.
         */
        std::vector<std::string> shownNames() const
        {
            std::vector<std::string> names;
            for (const auto place : view->shownCheckpoints()) {
                names.push_back(file[place].name);
            }
            return names;
        }
    };
}

TEST_CASE("CheckpointsView: the character's checkpoints with a save, and those of no character, newest first, under Save here")
{
    TestSetup setup;

    CHECK(setup.shownNames() == std::vector<std::string>{ "Combat test", "Lighting test", "New game" });
    CHECK(targetAt(ROW, "checkpoints.here"));
    CHECK(targetAt(BUTTON, "checkpoints.here/Save"));
    CHECK(targetAt(ROW, "checkpoint:Combat test (_8B197FC5)"));
    CHECK_FALSE(targetAt(ROW, "checkpoint:Other character (_26BDD57B)"));
    CHECK_FALSE(targetAt(ROW, "checkpoint:Deleted (_8B197FC5)"));
}

TEST_CASE("CheckpointsView: Save with no name makes a checkpoint, which the list shows first")
{
    TestSetup setup;

    pressTarget(setup.panel, BUTTON, "checkpoints.here/Save");
    drawFrames(setup.panel, 2);

    CHECK(setup.shownNames().front() == "Here");
}

TEST_CASE("CheckpointsView: Load runs at once with the checkpoint's save file, and asks nothing")
{
    TestSetup setup;

    setup.pressLoad("checkpoint:Combat test (_8B197FC5)");

    CHECK(setup.loaded == std::vector<std::string>{ "Combat test (_8B197FC5)" });
    CHECK_FALSE(setup.panel.confirmation());
}

TEST_CASE("CheckpointsView: Delete asks first, and once confirmed the checkpoint's row is gone")
{
    TestSetup setup;
    constexpr auto KEY = "checkpoint:Lighting test (_8B197FC5)";
    CHECK(targetAt(BUTTON, std::string(KEY) + "/Delete"));

    pressTarget(setup.panel, BUTTON, std::string(KEY) + "/Delete");
    REQUIRE(setup.panel.confirmation());
    CHECK(setup.panel.confirmation()->actionId == areas::developer::DELETE_CHECKPOINT);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Combat test", "Lighting test", "New game" });

    CHECK(pressTarget(setup.panel, BUTTON, common::text("action.session.deleteCheckpoint.confirm.verb")));
    CHECK_FALSE(setup.panel.confirmation());
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Combat test", "New game" });
    CHECK_FALSE(targetAt(ROW, KEY));
    CHECK(setup.loaded.empty());
}

TEST_CASE("CheckpointsView: Cancel deletes nothing, and the help line on Delete says what it does")
{
    TestSetup setup;
    constexpr auto KEY = "checkpoint:Combat test (_8B197FC5)";

    pointAt(setup.panel, BUTTON, std::string(KEY) + "/Delete");
    CHECK(setup.panel.helpLine().text().find(common::text("action.session.deleteCheckpoint.help")) != std::string::npos);

    pressTarget(setup.panel, BUTTON, std::string(KEY) + "/Delete");
    REQUIRE(setup.panel.confirmation());
    CHECK(pressTarget(setup.panel, BUTTON, common::text("confirm.cancel")));
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Combat test", "Lighting test", "New game" });
}

TEST_CASE("CheckpointsView: in a Survival save Save here saves nothing and says why, and Load still runs")
{
    TestSetup setup;
    setup.survival = true;
    drawFrames(setup.panel, 2);

    pressTarget(setup.panel, BUTTON, "checkpoints.here/Save");
    drawFrames(setup.panel, 2);
    CHECK(setup.file.size() == 5);
    pointAt(setup.panel, ROW, "checkpoints.here");
    CHECK(setup.panel.helpLine().text().find("Not available: a Survival save saves only in a bed.") != std::string::npos);

    setup.pressLoad("checkpoint:Lighting test (_8B197FC5)");
    CHECK(setup.loaded == std::vector<std::string>{ "Lighting test (_8B197FC5)" });
}

TEST_CASE("CheckpointsView: the help line says where it was made, the game's time, when it was saved and what Load does")
{
    TestSetup setup;

    pointAt(setup.panel, ROW, "checkpoint:Combat test (_8B197FC5)");
    const auto help = setup.panel.helpLine().text();
    CHECK(help.find("Combat test: Corvega Assembly Plant, 21:14 in game; saved 6 December") != std::string::npos);
    CHECK(help.find("Combat test: Combat test") == std::string::npos);
    CHECK(help.find("09:41.") != std::string::npos);
    CHECK(help.find("Load loses the progress since then; what is on now stays on.") != std::string::npos);
}

TEST_CASE("CheckpointsView: the search shows the checkpoints it finds by name, and a new character sees only those of none")
{
    TestSetup setup;

    setup.panel.setSearchQuery("lighting");
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Lighting test" });

    setup.panel.setSearchQuery("");
    setup.playerId = "11111111";
    setup.view->shown(false);
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "New game" });
}
