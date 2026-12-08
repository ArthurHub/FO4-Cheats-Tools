#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <set>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/navigation/NavigationActions.h"
#include "areas/navigation/TestCellsView.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::navigation::TestCellsView;
using navigation::TEST_CELLS;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";

    /**
     * A row's whole rectangle as the last frame drew it, by its key.
     */
    ImRect rowRect(const std::string_view key)
    {
        for (const auto& target : controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                return target.rect;
            }
        }
        return {};
    }

    /**
     * The panel with Navigation » Test cells only, over a load order with the plugins given. The host records each Go.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::set<std::string> plugins{ "Fallout4.esm", "DLCRobot.esm", "DLCCoast.esm", "DLCworkshop02.esm", "DLCNukaWorld.esm" };
        std::vector<std::string> gone;
        std::shared_ptr<TestCellsView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<TestCellsView>(areas::navigation::TestCellsHost{ .loaded =
                                                                                         [this](const navigation::TestCell& cell) {
                                                                                             return plugins.contains(std::string(cell.plugin));
                                                                                         },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        CHECK(actionId == areas::navigation::GO_TEST_CELL);
                        gone.push_back(std::get<std::string>(params.at("cell")));
                        onResult(actions::ActionResult::done("Going."));
                    } });
            panel.setAreas({ { .id = "navigation", .pages = { { .id = "testCells", .view = view } } }, { .id = "developer", .pages = { { .id = "session" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        /**
         * The editor IDs of the cells the list shows.
         */
        std::vector<std::string> shownIds() const
        {
            std::vector<std::string> ids;
            for (const auto place : view->shownCells()) {
                ids.emplace_back(TEST_CELLS[place].editorId);
            }
            return ids;
        }

        /**
         * A press in the middle of a row's Go button, in the value's place before the slot.
         */
        void pressGo(const std::string_view key)
        {
            const auto rect = rowRect(key);
            const controls::SliderLayout layout;
            for (const bool pressed : { false, false, true, false, false }) {
                test_panel::drawFrame(panel, ImVec2(rect.Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, rect.GetCenter().y), pressed);
            }
        }
    };
}

TEST_CASE("TestCellsView: lists every cell of the table under a folding heading per plugin")
{
    TestSetup setup;

    CHECK(setup.view->shownCells().size() == TEST_CELLS.size());
    CHECK(targetAt(ROW, "QASmoke"));
    // Fallout4.esm's 13 fill the pane, so it is folded to see the others' headings
    pressTarget(setup.panel, ROW, "section:Fallout4.esm");
    drawFrames(setup.panel, 2);
    for (const auto plugin : { "Fallout4.esm", "DLCRobot.esm", "DLCCoast.esm", "DLCworkshop02.esm", "DLCNukaWorld.esm" }) {
        CHECK(targetAt(ROW, std::string("section:") + plugin));
    }
    CHECK_FALSE(targetAt(ROW, "QASmoke"));
}

TEST_CASE("TestCellsView: a cell whose plugin the load order lacks is left out, and one plugin's cells have no heading")
{
    TestSetup setup;
    setup.plugins = { "Fallout4.esm" };
    setup.view->shown(false);
    drawFrames(setup.panel, 2);

    CHECK(setup.shownIds().size() == 13);
    CHECK_FALSE(targetAt(ROW, "section:Fallout4.esm"));
    CHECK_FALSE(targetAt(ROW, "testau"));
}

TEST_CASE("TestCellsView: a press on Go runs it with the cell's editor ID, and one on its name runs nothing")
{
    TestSetup setup;

    const auto rect = rowRect("DebugRange");
    for (const bool pressed : { false, false, true, false, false }) {
        test_panel::drawFrame(setup.panel, ImVec2(rect.Min.x + 40.0f, rect.GetCenter().y), pressed);
    }
    CHECK(setup.gone.empty());

    setup.pressGo("DebugRange");
    CHECK(setup.gone == std::vector<std::string>{ "DebugRange" });
}

TEST_CASE("TestCellsView: the help line says what the cell is for, and what Go does")
{
    TestSetup setup;

    pointAt(setup.panel, ROW, "DebugRange");
    const auto help = setup.panel.helpLine().text();
    CHECK(help.find("A firing range") != std::string::npos);
    CHECK(help.find("Go moves you into the cell") != std::string::npos);
}

TEST_CASE("TestCellsView: the search finds a cell by a word of its editor ID, and counts it")
{
    TestSetup setup;

    setup.panel.setSearchQuery("range");
    drawFrames(setup.panel, 2);
    CHECK(setup.shownIds() == std::vector<std::string>{ "DebugRange" });

    setup.panel.setSearchQuery("unused theater");
    drawFrames(setup.panel, 2);
    CHECK(setup.shownIds() == std::vector<std::string>{ "zUnusedTheater46A", "zUnusedTheaterLaundromat" });
    CHECK(setup.view->search(search::SearchQuery("test")) == 5);
}

TEST_CASE("TestCellsView: every cell of the table has its help line")
{
    test_texts::loadEnglish();
    for (const auto& cell : TEST_CELLS) {
        CHECK(common::Texts::get().has(std::format("testCell.{}.help", cell.editorId)));
    }
}
