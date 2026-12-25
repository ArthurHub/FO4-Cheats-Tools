#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../ui/TestPanel.h"
#include "SampleCells.h"
#include "areas/navigation/CellsView.h"
#include "areas/navigation/NavigationActions.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::navigation::CellsView;
using navigation::CellKind;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";
    constexpr auto SQUARE = "section:square";

    /**
     * The panel with Navigation » Cells only, over the sample's cells. The host records each run it is asked.
     */
    struct TestSetup : test_panel::PanelFixture
    {
        navigation::CellIndex index = sample_cells::index();
        bool read = true;
        std::vector<std::pair<std::string, actions::ParamValues>> runs;
        std::shared_ptr<CellsView> view;

        TestSetup()
        {
            view = std::make_shared<CellsView>(areas::navigation::CellsHost{ .index =
                                                                                 [this] {
                                                                                     return read ? &index : nullptr;
                                                                                 },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        runs.emplace_back(actionId, params);
                        onResult(actions::ActionResult::done("Going."));
                    } });
            panel.setAreas({ { .id = "navigation", .pages = { { .id = "cells", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        /**
         * The sections' ids, each with what its cells are listed by.
         */
        std::vector<std::pair<std::string, std::vector<std::string>>> shown() const
        {
            std::vector<std::pair<std::string, std::vector<std::string>>> sections;
            for (const auto& section : view->sections()) {
                std::vector<std::string> names;
                for (const auto place : section.places) {
                    names.push_back(index.cells()[place].shown());
                }
                sections.emplace_back(section.id, std::move(names));
            }
            return sections;
        }
    };
}

TEST_CASE("CellsView: the interiors and the named exteriors in sections, By square folded above them")
{
    TestSetup setup;

    CHECK(setup.shown() == std::vector<std::pair<std::string, std::vector<std::string>>>{ { "square", {} },
                               { "interiors", { "Abernathy Farm Cellar", "Boston Public Library", "QASmoke" } },
                               { "exteriors", { "AbernathyFarmExt", "PoseidonEnergyTurbineExt" } } });
    CHECK(targetAt(ROW, SQUARE));
    CHECK_FALSE(targetAt(ROW, "cells.worldspace"));
    CHECK(targetAt(ROW, "Fallout4.esm:0x1F7A9"));
}

TEST_CASE("CellsView: an interior's Go runs with its form, an exterior's with its worldspace and square, on the button only")
{
    TestSetup setup;

    pressTarget(setup.panel, ROW, "Fallout4.esm:0x1F7A9");
    CHECK(setup.runs.empty());
    test_panel::pressBeforeSlot(setup.panel, "Fallout4.esm:0x1F7A9", test_panel::PLAIN_BUTTON);
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].first == areas::navigation::GO_CELL);
    CHECK(std::get<actions::FormRef>(setup.runs[0].second.at("cell")).localId == 0x1F7A9);
    pointAt(setup.panel, ROW, "Fallout4.esm:0x1F7A9");
    CHECK(setup.panel.helpLine().text().find("0001F7A9") != std::string::npos);
    CHECK(setup.panel.helpLine().text().find("Going.") != std::string::npos);

    setup.view->setKind(CellKind::Exterior);
    drawFrames(setup.panel, 2);
    test_panel::pressBeforeSlot(setup.panel, "Fallout4.esm:0xDB45", test_panel::PLAIN_BUTTON);
    REQUIRE(setup.runs.size() == 2);
    CHECK(setup.runs[1].first == areas::navigation::GO_SQUARE);
    CHECK(std::get<actions::FormRef>(setup.runs[1].second.at("worldspace")).localId == 0x3C);
    CHECK(std::get<int>(setup.runs[1].second.at("x")) == 2);
    CHECK(std::get<int>(setup.runs[1].second.at("y")) == 7);
}

TEST_CASE("CellsView: By square goes to the worldspace's center, and is disabled where there is no cell")
{
    TestSetup setup;
    pressTarget(setup.panel, ROW, SQUARE);
    drawFrames(setup.panel, 2);
    REQUIRE(targetAt(ROW, "cells.go"));

    test_panel::pressBeforeSlot(setup.panel, "cells.go", test_panel::PLAIN_BUTTON);
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].first == areas::navigation::GO_SQUARE);
    CHECK(std::get<int>(setup.runs[0].second.at("x")) == 0);
    CHECK(std::get<int>(setup.runs[0].second.at("y")) == 0);

    // a step to 1, 0, where the sample has none
    test_panel::pressBeforeSlot(setup.panel, "cells.x", controls::SliderLayout{}.valueWidth + 30.0f);
    pointAt(setup.panel, ROW, "cells.go");
    CHECK(setup.panel.helpLine().text().find("has no cell at 1, 0") != std::string::npos);
    test_panel::pressBeforeSlot(setup.panel, "cells.go", test_panel::PLAIN_BUTTON);
    CHECK(setup.runs.size() == 1);
}

TEST_CASE("CellsView: a search finds cells of every plugin and type by name and editor ID, without By square")
{
    TestSetup setup;
    setup.view->setSource(1);
    drawFrames(setup.panel, 1);

    CHECK(setup.view->search(search::SearchQuery("abernathy")) == 2);
    setup.view->shown(true);
    drawFrames(setup.panel, 2);
    CHECK(setup.shown() == std::vector<std::pair<std::string, std::vector<std::string>>>{ { "interiors", { "Abernathy Farm Cellar" } }, { "exteriors", { "AbernathyFarmExt" } } });
    CHECK(setup.view->search(search::SearchQuery("BostonPublicLibrary01")) == 1);
}

TEST_CASE("CellsView: while the cells are read the page says so, and counts none")
{
    TestSetup setup;
    setup.read = false;
    drawFrames(setup.panel, 2);

    CHECK_FALSE(targetAt(ROW, "Fallout4.esm:0x1F7A9"));
    CHECK(setup.view->search(search::SearchQuery("smoke")) == 0);
}
