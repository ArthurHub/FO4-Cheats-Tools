#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../ui/TestPanel.h"
#include "areas/items/BulkActions.h"
#include "areas/items/KitsView.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::items::ItemKit;
using areas::items::KitsRead;
using areas::items::KitsView;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";

    /**
     * A kit of one item, in a section (none for Kits).
     */
    ItemKit kit(const std::string& name, const std::string& section = {})
    {
        return { .name = name, .section = section, .items = { { .plugin = "Fallout4.esm", .localId = 0x23736, .count = 25 } } };
    }

    /**
     * The panel with Items » Kits only, over the read given. The host records each Add.
     */
    struct TestSetup : test_panel::PanelFixture
    {
        KitsRead read{ .kits = { kit("Survival kit"), kit("Hunting Rifle with scopes", "Scopes"), kit("Chems"), kit("Laser Rifle with scopes", "Scopes") } };
        std::vector<std::string> added;
        std::shared_ptr<KitsView> view;

        TestSetup()
        {
            view = std::make_shared<KitsView>(areas::items::KitsHost{ .kits =
                                                                          [this] {
                                                                              return read;
                                                                          },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        CHECK(actionId == areas::items::ADD_KIT);
                        added.push_back(std::get<std::string>(params.at("kit")));
                        onResult(actions::ActionResult::done("Added Chems: 1 items."));
                    } });
            panel.setAreas({ { .id = "items", .pages = { { .id = "kits", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }
    };
}

TEST_CASE("KitsView: the kits by the sections the file names, in its order, a kit with none in Kits")
{
    TestSetup setup;

    CHECK(setup.view->shownKits() == std::vector<std::string>{ "Survival kit", "Chems", "Hunting Rifle with scopes", "Laser Rifle with scopes" });
    CHECK(targetAt(ROW, "section:Kits"));
    CHECK(targetAt(ROW, "section:Scopes"));
    CHECK(targetAt(ROW, KitsView::rowKey("Chems")));

    pressTarget(setup.panel, ROW, "section:Scopes");
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt(ROW, KitsView::rowKey("Hunting Rifle with scopes")));
}

TEST_CASE("KitsView: kits of one section have no heading")
{
    TestSetup setup;
    setup.read.kits = { kit("Survival kit"), kit("Chems") };
    setup.view->shown(false);
    drawFrames(setup.panel, 2);

    CHECK(setup.view->shownKits() == std::vector<std::string>{ "Survival kit", "Chems" });
    CHECK_FALSE(targetAt(ROW, "section:Kits"));
}

TEST_CASE("KitsView: a press on Add runs it with the kit's name, and one on its name runs nothing")
{
    TestSetup setup;

    test_panel::pressName(setup.panel, KitsView::rowKey("Chems"));
    CHECK(setup.added.empty());

    test_panel::pressButton(setup.panel, KitsView::rowKey("Chems"));
    CHECK(setup.added == std::vector<std::string>{ "Chems" });
    pointAt(setup.panel, ROW, KitsView::rowKey("Chems"));
    const auto help = setup.panel.helpLine().text();
    CHECK(help.find("Added Chems: 1 items.") != std::string::npos);
    CHECK(help.find(common::pluralText("items.kits.row.help", 1, 1)) != std::string::npos);
}

TEST_CASE("KitsView: the search finds a kit by its name, and counts it")
{
    TestSetup setup;

    setup.panel.setSearchQuery("laser");
    drawFrames(setup.panel, 2);
    CHECK(setup.view->shownKits() == std::vector<std::string>{ "Laser Rifle with scopes" });
    CHECK(setup.view->search(search::SearchQuery("scopes")) == 2);
    CHECK(setup.view->search(search::SearchQuery("survival")) == 1);
}

TEST_CASE("KitsView: a file with no kit, or one with an error, lists none")
{
    TestSetup setup;
    setup.read = KitsRead{ .error = "line 3: expected a value" };
    setup.view->shown(false);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->shownKits().empty());

    setup.read = KitsRead{};
    setup.view->shown(false);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->shownKits().empty());
    CHECK(setup.view->search(search::SearchQuery("survival")) == 0);
}
