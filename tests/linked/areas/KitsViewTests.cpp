#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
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
     * A row's whole rectangle as the last frame drew it, by its key; none where it was not drawn.
     */
    std::optional<ImRect> rowRect(const std::string_view key)
    {
        for (const auto& target : controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                return target.rect;
            }
        }
        return std::nullopt;
    }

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
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        KitsRead read{ .kits = { kit("Survival kit"), kit("Hunting Rifle with scopes", "Scopes"), kit("Chems"), kit("Laser Rifle with scopes", "Scopes") } };
        std::vector<std::string> added;
        std::shared_ptr<KitsView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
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

        /**
         * A press in the middle of a row's Add button, in the value's place before the slot.
         */
        void pressAdd(const std::string_view key)
        {
            const auto at = rowRect(key);
            REQUIRE(at);
            const controls::SliderLayout layout;
            for (const bool pressed : { false, false, true, false, false }) {
                test_panel::drawFrame(panel, ImVec2(at->Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, at->GetCenter().y), pressed);
            }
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

    const auto at = rowRect(KitsView::rowKey("Chems"));
    REQUIRE(at);
    for (const bool pressed : { false, false, true, false, false }) {
        test_panel::drawFrame(setup.panel, ImVec2(at->Min.x + 40.0f, at->GetCenter().y), pressed);
    }
    CHECK(setup.added.empty());

    setup.pressAdd(KitsView::rowKey("Chems"));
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
