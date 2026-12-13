#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "TestPanel.h"
#include "core/common/Texts.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"

using namespace cheats_tools;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;

namespace
{
    constexpr std::string_view ROW = "row";

    /**
     * A page of two action rows and a switch drawn with their list's results. A press on a row runs nothing but keeps
     * the result given for it, and each ask of a row's help is counted.
     */
    class RowsView : public ui::PageView
    {
    public:
        explicit RowsView(const ui::RowResults::Keeps keeps)
            : results(keeps)
        {}

        ui::RowResults results;
        actions::ActionResult given = actions::ActionResult::done("Done.");
        bool on = false;
        int helpAsks = 0;
        std::vector<std::string> pressed;

        std::optional<ui::PointedRow> draw(float, float) override
        {
            std::optional<ui::PointedRow> pointed;
            for (const auto* key : { "first", "second" }) {
                std::size_t stop = 0;
                const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
                    { .key = key,
                        .label = key,
                        .buttonText =
                            [](int) {
                                return std::string("Go");
                            } },
                    stop,
                    results,
                    [&](const ui::ActionRowDrawn&) {
                        ++helpAsks;
                        return std::string("Help of ") + key + ".";
                    });
                if (drawn.pressed) {
                    pressed.emplace_back(key);
                    results.keeper(key)(given);
                }
                if (drawn.pointed) {
                    pointed = drawn.pointed;
                }
            }
            const auto row = ui::drawSwitchRow({ .name = "Switch", .on = on, .key = "switch" }, results, [] {
                return std::string("Help of the switch.");
            });
            if (row.pressed) {
                on = !on;
                results.set("switch", given);
            }
            if (row.pointed) {
                pointed = row.pointed;
            }
            return pointed;
        }
    };

    /**
     * The panel with the rows' page only, shown and drawn.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::shared_ptr<RowsView> view;

        explicit TestSetup(const ui::RowResults::Keeps keeps = ui::RowResults::Keeps::Last)
            : view(std::make_shared<RowsView>(keeps))
        {
            test_texts::loadEnglish();
            panel.setAreas({ { .id = "items", .pages = { { .id = "browser", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }
    };
}

TEST_CASE("RowResults: a list that keeps the last result drops the other rows' as a row gets one")
{
    ui::RowResults results;

    results.set("first", actions::ActionResult::refused("Refused."));
    CHECK(results.mark("first") == controls::Mark::Warning);
    REQUIRE(results.result("first"));
    CHECK(results.result("first")->message == "Refused.");

    results.set("second", actions::ActionResult::failed("Failed."));
    CHECK(results.mark("second") == controls::Mark::Error);
    CHECK(results.mark("first") == controls::Mark::None);
    CHECK(results.result("first") == nullptr);

    // the same row's next result replaces its last
    results.set("second", actions::ActionResult::done("Done."));
    CHECK(results.mark("second") == controls::Mark::Info);
}

TEST_CASE("RowResults: a list that keeps each row's result keeps it until it is dropped or the list is cleared")
{
    ui::RowResults results(ui::RowResults::Keeps::Each);

    results.set("first", actions::ActionResult::refused("Refused."));
    results.set("second", actions::ActionResult::failed("Failed."));
    CHECK(results.mark("first") == controls::Mark::Warning);
    CHECK(results.mark("second") == controls::Mark::Error);

    results.drop("first");
    CHECK(results.mark("first") == controls::Mark::None);
    CHECK(results.mark("second") == controls::Mark::Error);

    results.clear();
    CHECK(results.result("second") == nullptr);
}

TEST_CASE("RowResults: a done result's mark is read as the ray leaves its row, its text staying for the help line")
{
    ui::RowResults results;
    results.keeper("first")(actions::ActionResult::done("Added."));
    REQUIRE(results.mark("first") == controls::Mark::Info);

    // the ray on another row reads nothing
    results.follow("second", true);
    results.follow("second", false);
    CHECK(results.mark("first") == controls::Mark::Info);

    results.follow("first", true);
    CHECK(results.mark("first") == controls::Mark::Info);
    results.follow("first", false);
    CHECK(results.mark("first") == controls::Mark::None);

    ui::PointedRow told{ .text = "First", .help = "Help." };
    results.tell("first", told);
    CHECK(told.result == "Added.");
    CHECK(told.status == actions::ResultStatus::Done);

    ui::PointedRow other{ .text = "Second", .help = "Help." };
    results.tell("second", other);
    CHECK(other.result.empty());
}

TEST_CASE("ActionRows: a row drawn with its list's results tells its help and its result, and asks its help only under the ray")
{
    TestSetup setup;
    CHECK(setup.view->helpAsks == 0);

    pointAt(setup.panel, ROW, "first");
    CHECK(setup.view->helpAsks > 0);
    CHECK(setup.panel.helpLine().text() == "first: Help of first.");

    setup.view->given = actions::ActionResult::refused("Not now.");
    pressTarget(setup.panel, ROW, "first");
    CHECK(setup.view->pressed == std::vector<std::string>{ "first" });
    CHECK(setup.view->results.mark("first") == controls::Mark::Warning);
    pointAt(setup.panel, ROW, "first");
    CHECK(setup.panel.helpLine().text().find("Not now.") != std::string::npos);
    CHECK(setup.panel.helpLine().text().find("Help of first.") != std::string::npos);

    // the other row tells its help alone, and its run takes the result from the first
    pressTarget(setup.panel, ROW, "second");
    CHECK(setup.view->results.mark("first") == controls::Mark::None);
    CHECK(setup.view->results.mark("second") == controls::Mark::Warning);
}

TEST_CASE("ActionRows: a switch row drawn with its list's results tells its help and its result")
{
    TestSetup setup(ui::RowResults::Keeps::Each);

    pointAt(setup.panel, ROW, "switch");
    CHECK(setup.panel.helpLine().text() == "Switch: Help of the switch.");

    setup.view->given = actions::ActionResult::failed("Broke.");
    pressTarget(setup.panel, ROW, "switch");
    CHECK(setup.view->on);
    CHECK(setup.view->results.mark("switch") == controls::Mark::Error);
    pointAt(setup.panel, ROW, "switch");
    CHECK(setup.panel.helpLine().text().find("Broke.") != std::string::npos);
}
