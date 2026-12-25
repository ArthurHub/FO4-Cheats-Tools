#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "../ui/TestPanel.h"
#include "areas/items/BulkActions.h"
#include "areas/items/BulkAddsView.h"
#include "areas/items/RemoveAll.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"

using namespace cheats_tools;
using areas::items::BulkAddsView;
using test_panel::drawFrames;

namespace
{
    constexpr std::string_view ROW = "row";

    /**
     * A run the view asked of the host: the action's id and its params.
     */
    struct Run
    {
        std::string id;
        actions::ParamValues params;
    };

    /**
     * The panel with Items » Bulk adds only, whose runs are recorded, and run through the panel as the
     * mod's host does: Remove every item is a destructive action of the registry, which asks first.
     */
    struct TestSetup : test_panel::PanelFixture
    {
        std::vector<Run> runs;
        int removes = 0;
        std::shared_ptr<BulkAddsView> view;

        TestSetup()
        {
            registry.add({ .id = areas::items::REMOVE_ALL,
                .actionClass = actions::ActionClass::Destructive,
                .run =
                    [this](const actions::Params&) {
                        ++removes;
                        return actions::ActionResult::done("Removed.");
                    },
                .ask = false });
            view =
                std::make_shared<BulkAddsView>(areas::items::BulkAddsHost{ .run = [this](const std::string& id, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    runs.push_back({ .id = id, .params = params });
                    panel.runRow(id, params, std::move(onResult));
                } });
            panel.setAreas({ { .id = "items", .pages = { { .id = "bulk", .view = view } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }
    };
}

TEST_CASE("BulkAddsView: a section's rows, each by its action, and no kit: they are a page of their own")
{
    TestSetup setup;
    for (const auto* key : { areas::items::ADD_COMPONENTS, areas::items::ADD_CAPS, areas::items::ADD_KEYS, areas::items::ADD_MAGAZINES, areas::items::ADD_BOBBLEHEADS }) {
        CHECK(test_panel::targetAt(ROW, key));
    }

    // the rows under them, out of the pane's sight, brought up by the search
    setup.panel.setSearchQuery("magazines");
    drawFrames(setup.panel, 2);
    for (const auto* key : { "items.addAmmo:held", "items.addAmmo:carried" }) {
        CHECK(test_panel::targetAt(ROW, key));
    }
    setup.panel.setSearchQuery("kit");
    drawFrames(setup.panel, 2);
    CHECK_FALSE(test_panel::targetAt(ROW, "kit:Survival kit"));
    CHECK(setup.view->search(search::SearchQuery("survival")) == 0);
}

TEST_CASE("BulkAddsView: a press on a row's button runs its action with the slider's amount")
{
    TestSetup setup;
    test_panel::pressButton(setup.panel, areas::items::ADD_CAPS);
    test_panel::pressButton(setup.panel, areas::items::ADD_BOBBLEHEADS);
    setup.panel.setSearchQuery("carried");
    drawFrames(setup.panel, 2);
    test_panel::pressButton(setup.panel, "items.addAmmo:carried");

    REQUIRE(setup.runs.size() == 3);
    CHECK(setup.runs[0].id == areas::items::ADD_CAPS);
    CHECK(setup.runs[0].params == actions::ParamValues{ { "count", 100 } });
    CHECK(setup.runs[1].id == areas::items::ADD_BOBBLEHEADS);
    CHECK(setup.runs[1].params.empty());
    CHECK(setup.runs[2].id == areas::items::ADD_AMMO);
    CHECK(setup.runs[2].params == actions::ParamValues{ { "weapons", std::string("carried") }, { "magazines", 1 } });
}

TEST_CASE("BulkAddsView: the panel's search keeps the rows whose names it finds, and counts them")
{
    TestSetup setup;
    CHECK(setup.view->search(search::SearchQuery("caps")) == 1);

    setup.panel.setSearchQuery("caps");
    drawFrames(setup.panel, 2);

    CHECK(test_panel::targetAt(ROW, areas::items::ADD_CAPS));
    CHECK_FALSE(test_panel::targetAt(ROW, areas::items::ADD_KEYS));
}

TEST_CASE("BulkAddsView: Remove every item runs at once, confirmed, with no confirmation")
{
    TestSetup setup;
    setup.panel.setSearchQuery("remove");
    drawFrames(setup.panel, 2);
    test_panel::pressButton(setup.panel, areas::items::REMOVE_ALL);

    CHECK_FALSE(setup.panel.confirmation());
    CHECK(setup.removes == 1);
    REQUIRE(setup.panel.lastResult());
    CHECK(setup.panel.lastResult()->result.message == "Removed.");
}

TEST_CASE("BulkAddsView: the mod's Remove every item is destructive and does not ask")
{
    actions::ActionRegistry registry;
    areas::items::registerRemoveAction(registry);
    const auto action = registry.find(areas::items::REMOVE_ALL);
    REQUIRE(action);
    CHECK(action->actionClass == actions::ActionClass::Destructive);
    CHECK_FALSE(action->ask);
}
