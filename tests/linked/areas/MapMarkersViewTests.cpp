#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/navigation/MapMarkersView.h"
#include "areas/navigation/NavigationActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::navigation::MapMarkersView;
using navigation::MarkerRecord;
using navigation::WorldspaceRecord;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";
    constexpr std::string_view BUTTON = "button";
    constexpr auto COMMONWEALTH = "Fallout4.esm:0x3C";
    constexpr auto FAR_HARBOR = "DLCCoast.esm:0xB0F";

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
     * A marker of a worldspace, its form ID also its local one, shown on the map or not.
     */
    MarkerRecord marker(const std::uint32_t formId, std::string plugin, std::string name, const std::uint32_t worldspace, const bool shown, const bool fastTravel = false,
        const bool disabled = false)
    {
        return { .formId = formId,
            .plugin = std::move(plugin),
            .localId = formId,
            .name = std::move(name),
            .worldspace = worldspace,
            .shown = shown,
            .fastTravel = fastTravel,
            .disabled = disabled };
    }

    /**
     * The panel with Navigation » Map markers only, over the Commonwealth's Sanctuary (shown, with fast travel), Concord
     * (not shown) and Lexington (shown, no fast travel), and Far Harbor's Nakano Residence (not shown, its reference
     * disabled). The host records each Go and each Show or Enable it is asked.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        navigation::MarkerList list{ { { .formId = 0x3C, .plugin = "Fallout4.esm", .localId = 0x3C, .pluginRank = 0, .name = "Commonwealth" },
                                         { .formId = 0x0300B0F, .plugin = "DLCCoast.esm", .localId = 0xB0F, .pluginRank = 3, .name = "Far Harbor" } },
            { marker(0x100, "Fallout4.esm", "Sanctuary", 0x3C, true, true),
                marker(0x200, "Fallout4.esm", "Concord", 0x3C, false),
                marker(0x400, "Fallout4.esm", "Lexington", 0x3C, true),
                marker(0x300, "DLCCoast.esm", "Nakano Residence", 0x0300B0F, false, false, true) } };
        std::vector<actions::FormRef> gone;
        std::vector<std::pair<std::string, actions::FormRef>> flagsSet;
        std::shared_ptr<MapMarkersView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<MapMarkersView>(areas::navigation::MapMarkersHost{ .markers =
                                                                                           [this] {
                                                                                               return &list;
                                                                                           },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        const auto ref = std::get<actions::FormRef>(params.at("marker"));
                        if (actionId == areas::navigation::GO_MARKER) {
                            gone.push_back(ref);
                            onResult(actions::ActionResult::done("Going."));
                            return;
                        }
                        flagsSet.emplace_back(actionId, ref);
                        onResult(actions::ActionResult::done("Shown."));
                    } });
            panel.setAreas({ { .id = "navigation", .pages = { { .id = "markers", .view = view } } }, { .id = "developer", .pages = { { .id = "session" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        /**
         * The names of the markers the list shows.
         */
        std::vector<std::string> shownNames() const
        {
            std::vector<std::string> names;
            for (const auto place : view->shownMarkers()) {
                names.push_back(list.markers()[place].record.name);
            }
            return names;
        }
    };
}

TEST_CASE("MapMarkersView: All worldspaces lists every marker under a folding heading per worldspace, in load order")
{
    TestSetup setup;

    CHECK(setup.shownNames() == std::vector<std::string>{ "Concord", "Lexington", "Sanctuary", "Nakano Residence" });
    CHECK(targetAt(ROW, std::string("section:") + COMMONWEALTH));
    CHECK(targetAt(ROW, std::string("section:") + FAR_HARBOR));
    CHECK(targetAt(ROW, "Fallout4.esm:0x100"));
}

TEST_CASE("MapMarkersView: one worldspace lists its markers alone, with no heading")
{
    TestSetup setup;

    setup.view->setFrom(2);
    drawFrames(setup.panel, 2);

    CHECK(setup.shownNames() == std::vector<std::string>{ "Nakano Residence" });
    CHECK_FALSE(targetAt(ROW, std::string("section:") + FAR_HARBOR));
    CHECK(targetAt(ROW, "DLCCoast.esm:0x300"));
}

TEST_CASE("MapMarkersView: a press on a marker's Go runs it with its reference, and one on its name runs nothing")
{
    TestSetup setup;

    const auto row = targetAt(ROW, "Fallout4.esm:0x200");
    REQUIRE(row);
    // on the name, at the row's left
    const auto rect = rowRect("Fallout4.esm:0x200");
    for (const bool pressed : { false, false, true, false, false }) {
        test_panel::drawFrame(setup.panel, ImVec2(rect.Min.x + 40.0f, rect.GetCenter().y), pressed);
    }
    CHECK(setup.gone.empty());

    // on Go, in the value's place before the slot
    const controls::SliderLayout layout;
    for (const bool pressed : { false, false, true, false, false }) {
        test_panel::drawFrame(setup.panel, ImVec2(rect.Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, rect.GetCenter().y), pressed);
    }

    REQUIRE(setup.gone.size() == 1);
    CHECK(setup.gone[0] == actions::FormRef{ .plugin = "Fallout4.esm", .localId = 0x200 });
}

TEST_CASE("MapMarkersView: the help line says what a marker's tag means, its worldspace, and a disabled reference")
{
    TestSetup setup;

    pointAt(setup.panel, ROW, "Fallout4.esm:0x200");
    const auto concord = setup.panel.helpLine().text();
    CHECK(concord.find("Not discovered:") != std::string::npos);
    CHECK(concord.find("in Commonwealth") != std::string::npos);

    pointAt(setup.panel, ROW, "Fallout4.esm:0x400");
    CHECK(setup.panel.helpLine().text().find("Not visited:") != std::string::npos);

    pointAt(setup.panel, ROW, "Fallout4.esm:0x100");
    const auto sanctuary = setup.panel.helpLine().text();
    CHECK(sanctuary.find("Not discovered") == std::string::npos);
    CHECK(sanctuary.find("Not visited") == std::string::npos);
    CHECK(sanctuary.find("Disabled") == std::string::npos);

    pointAt(setup.panel, ROW, "DLCCoast.esm:0x300");
    CHECK(setup.panel.helpLine().text().find("Disabled in the game") != std::string::npos);
}

TEST_CASE("MapMarkersView: a marker's row has Discover while it is not on the map, Visit while it has no fast travel, and none once visited")
{
    TestSetup setup;

    CHECK(targetAt(BUTTON, "Fallout4.esm:0x200/Discover"));
    CHECK(targetAt(BUTTON, "Fallout4.esm:0x400/Visit"));
    CHECK_FALSE(targetAt(BUTTON, "Fallout4.esm:0x100/Discover"));
    CHECK_FALSE(targetAt(BUTTON, "Fallout4.esm:0x100/Visit"));

    pressTarget(setup.panel, BUTTON, "Fallout4.esm:0x200/Discover");
    pressTarget(setup.panel, BUTTON, "Fallout4.esm:0x400/Visit");

    REQUIRE(setup.flagsSet.size() == 2);
    CHECK(setup.flagsSet[0] == std::pair<std::string, actions::FormRef>{ areas::navigation::DISCOVER_MARKER, { .plugin = "Fallout4.esm", .localId = 0x200 } });
    CHECK(setup.flagsSet[1] == std::pair<std::string, actions::FormRef>{ areas::navigation::VISIT_MARKER, { .plugin = "Fallout4.esm", .localId = 0x400 } });
    // a press on the button is not Go's
    CHECK(setup.gone.empty());
}

TEST_CASE("MapMarkersView: Filter lists the markers enabled, discovered or visited, and a search opens the page with none")
{
    TestSetup setup;

    setup.view->setFilter(1);
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Concord", "Lexington", "Sanctuary" });
    setup.view->setFilter(2);
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Lexington", "Sanctuary" });
    setup.view->setFilter(3);
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Sanctuary" });

    setup.panel.setSearchQuery("nakano");
    setup.panel.openFrontPage();
    drawFrames(setup.panel, 1);
    REQUIRE(pressTarget(setup.panel, "area", "navigation"));
    drawFrames(setup.panel, 2);
    CHECK(setup.view->filter() == 0);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Nakano Residence" });
}

TEST_CASE("MapMarkersView: searched while it is shown, its filters stay, and the empty list counts the markers of every worldspace")
{
    TestSetup setup;
    setup.view->setFilter(3);
    drawFrames(setup.panel, 2);

    setup.panel.setSearchQuery("nakano");
    drawFrames(setup.panel, 2);
    CHECK(setup.view->filter() == 3);
    CHECK(setup.shownNames().empty());
    CHECK(setup.view->matchesElsewhere() == 1);
}

TEST_CASE("MapMarkersView: the panel's search counts the markers it finds, and opening the page shows them from every worldspace")
{
    TestSetup setup;
    setup.view->setFrom(1);
    drawFrames(setup.panel, 2);

    setup.panel.setSearchQuery("nakano");
    setup.panel.openFrontPage();
    drawFrames(setup.panel, 1);
    REQUIRE(pressTarget(setup.panel, "area", "navigation"));
    drawFrames(setup.panel, 2);

    CHECK(setup.view->from() == 0);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Nakano Residence" });
    CHECK(targetAt(ROW, "DLCCoast.esm:0x300"));
}
