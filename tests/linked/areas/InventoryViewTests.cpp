#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/target/InventoryActions.h"
#include "areas/target/InventoryView.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::target::CarriedItem;
using items::ItemType;
using test_panel::drawFrame;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::targetAt;

namespace
{
    /**
     * The panel with Target » Inventory only, over what a raider carries; each run is kept with what gives its result.
     */
    struct TestSetup
    {
        struct Run
        {
            std::string action;
            actions::ParamValues params;
            ui::RowResultHandler onResult;
        };

        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::uint32_t picked = 0xFF001B2E;
        std::optional<std::vector<CarriedItem>> carried{ {
            { .formId = 0x00024F55, .type = ItemType::Weapon, .name = "Pipe Pistol", .plugin = "Fallout4.esm", .equipped = true, .equippable = true },
            { .formId = 0x000FE269, .type = ItemType::Weapon, .name = "Baseball Bat", .plugin = "Fallout4.esm", .equippable = true },
            { .formId = 0x00023736, .type = ItemType::Aid, .name = "Stimpak", .plugin = "Fallout4.esm", .count = 3 },
            { .formId = 0x000866A5, .type = ItemType::Key, .name = "Cell Key", .plugin = "Fallout4.esm", .quest = true },
        } };
        std::vector<Run> runs;
        std::shared_ptr<areas::target::InventoryView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<areas::target::InventoryView>(areas::target::InventoryHost{ .picked =
                                                                                                    [this] {
                                                                                                        return picked;
                                                                                                    },
                .items =
                    [this] {
                        return carried;
                    },
                .run =
                    [this](const std::string& action, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                        runs.push_back({ action, params, std::move(onResult) });
                    } });
            panel.setAreas({ { .id = "target", .pages = { { .id = "nearby" }, { .id = "inventory", .view = view } } } });
            panel.openPage(0, 1);
            drawFrames(panel, 2);
        }

        /**
         * Presses in a row at a distance from its slot's left edge.
         */
        void press(const std::string& key, const float fromSlot)
        {
            for (const auto& target : ui::controls::targets().targets()) {
                if (target.kind == "row" && target.key == key) {
                    const ImVec2 at(target.rect.Max.x - ui::slotWidth() - fromSlot, target.rect.GetCenter().y);
                    for (const bool pressed : { false, false, true, false, false }) {
                        drawFrame(panel, at, pressed);
                    }
                    return;
                }
            }
            FAIL("no row " << key);
        }
    };
}

TEST_CASE("Inventory: what the pick carries by type, a stack with its count, and what was removed is gone after the run")
{
    TestSetup setup;
    CHECK(targetAt("row", "section:weapons"));
    CHECK(targetAt("row", "section:aid"));
    CHECK(targetAt("row", "section:keys"));
    CHECK_FALSE(targetAt("row", "section:armor"));

    setup.press("00023736:0", 20.0f);
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].action == areas::target::REMOVE_ITEM);
    CHECK(setup.runs[0].params == actions::ParamValues{ { areas::target::ITEM_PARAM, std::string("00023736") }, { areas::target::STACK_PARAM, 0 } });

    std::erase_if(*setup.carried, [](const CarriedItem& item) {
        return item.type == ItemType::Aid;
    });
    setup.runs[0].onResult(actions::ActionResult::done(""));
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt("row", "section:aid"));
}

TEST_CASE("Inventory: Equip before Remove for what the actor can hold, off for what it holds, and a quest's item is not removed")
{
    TestSetup setup;
    pointAt(setup.panel, "row", "000866A5:0");
    CHECK(std::string(setup.panel.helpLine().text()).find("A quest needs it") != std::string::npos);
    setup.press("000866A5:0", 20.0f);
    CHECK(setup.runs.empty());

    setup.press("000FE269:0", 160.0f);
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].action == areas::target::EQUIP_ITEM);
    setup.press("00024F55:0", 160.0f);
    CHECK(setup.runs.size() == 1);
}

TEST_CASE("Inventory: the search narrows it by name, and nothing picked says so")
{
    TestSetup setup;
    setup.panel.setSearchQuery("stim");
    drawFrames(setup.panel, 2);
    CHECK(targetAt("row", "00023736:0"));
    CHECK_FALSE(targetAt("row", "00024F55:0"));

    setup.panel.setSearchQuery("");
    setup.picked = 0;
    setup.carried.reset();
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt("row", "00023736:0"));
}
