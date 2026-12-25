#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/items/ItemStatsView.h"
#include "areas/items/StatEdits.h"
#include "core/imgui/controls/Targets.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::items::ItemStatsView;
using areas::items::ModStack;
using cheats_tools::items::ItemSheet;
using cheats_tools::items::ItemType;
using cheats_tools::items::StatKind;
using test_panel::drawFrame;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";
    constexpr std::uint32_t RIFLE = 0xDF42E;
    constexpr std::uint32_t CHEST = 0x7B9C6;
    constexpr auto ENERGY = "type:00060A81";

    /**
     * The panel with Items » Stats over a held rifle, whose damage is changed, and a worn leather chest; its runs are
     * recorded.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::vector<ModStack> stacks{
            { .formId = RIFLE, .plugin = "Fallout4.esm", .localId = RIFLE, .name = "Combat Rifle", .equipped = true, .target = { .kind = ItemType::Weapon } },
            { .formId = CHEST, .plugin = "Fallout4.esm", .localId = CHEST, .stack = 1, .name = "Leather Chest Piece", .equipped = true, .target = { .kind = ItemType::Armor } },
        };
        ItemSheet rifle{ .kind = StatKind::Gun,
            .stats = { { .id = "damage", .section = "damage", .value = std::int32_t{ 60 }, .start = std::int32_t{ 33 } },
                { .id = "speed", .section = "attack", .value = 1.0f },
                { .id = "capacity", .section = "attack", .value = std::int32_t{ 20 } },
                { .id = "spreadLeast", .section = "aim", .value = 1.5f, .readOnly = true },
                { .id = "weight", .section = "item", .value = 11.0f } },
            .ammo = ".45 Round",
            .projectile = "10mm bullet",
            .mods = "Standard Receiver, Short Barrel",
            .shotsPerSecond = 5.0f };
        ItemSheet chest{ .kind = StatKind::Armor,
            .stats = { { .id = "rating", .section = "resistances", .value = std::int32_t{ 8 } },
                { .id = ENERGY, .section = "resistances", .name = "Resistance, energy", .value = std::int32_t{ 13 } } },
            .ownData = false };
        std::vector<std::pair<std::string, actions::ParamValues>> runs;
        actions::ActionResult result = actions::ActionResult::done("Set.");
        std::shared_ptr<ItemStatsView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<ItemStatsView>(areas::items::ItemStatsHost{ .stacks =
                                                                                    [this] {
                                                                                        return stacks;
                                                                                    },
                .itemName =
                    [](const std::string& name) {
                        return name;
                    },
                .sheet =
                    [this](const std::uint32_t formId, int) {
                        return std::optional(formId == RIFLE ? rifle : chest);
                    },
                .run =
                    [this](const std::string& action, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        runs.emplace_back(action, params);
                        onResult(result);
                    } });
            panel.setAreas({ { .id = "items", .pages = { { .id = "stats", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        std::string helpOf(const std::string_view key)
        {
            pointAt(panel, ROW, key);
            return std::string(panel.helpLine().text());
        }
    };

    /**
     * A value typed in a row's box, at the right of its control column, and Enter.
     */
    void typeValue(ui::ToolPanel& panel, const std::string_view key, const char* text)
    {
        ImRect rect;
        for (const auto& target : ui::controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                rect = target.rect;
            }
        }
        REQUIRE(rect.GetWidth() > 0.0f);
        const ImVec2 at(rect.Max.x - ui::slotWidth() - 30.0f, rect.GetCenter().y);
        for (const bool pressed : { false, false, true, false, false }) {
            drawFrame(panel, at, pressed);
        }
        ImGui::GetIO().AddInputCharactersUTF8(text);
        drawFrames(panel, 2);
        for (const bool down : { true, false }) {
            ImGui::GetIO().AddKeyEvent(ImGuiKey_Enter, down);
            drawFrames(panel, 1);
        }
        drawFrames(panel, 1);
    }

    const actions::FormRef RIFLE_FORM{ .plugin = "Fallout4.esm", .localId = RIFLE };
}

TEST_CASE("ItemStatsView: the held weapon's stats with its ammo, projectile and mods, and another item's once picked")
{
    TestSetup setup;
    CHECK(setup.view->choice().names() == std::vector<std::string>{ "Combat Rifle", "Leather Chest Piece" });
    CHECK(setup.view->choice().details() == std::vector<std::string>{ "held", "worn" });
    for (const auto key : { "statsPage.item", "damage", "speed", "capacity", "ammo", "projectile" }) {
        INFO(key);
        CHECK(targetAt(ROW, key));
    }
    CHECK_FALSE(targetAt(ROW, "rating"));

    setup.view->pick(1);
    drawFrames(setup.panel, 2);
    CHECK(targetAt(ROW, "rating"));
    CHECK(targetAt(ROW, ENERGY));
    CHECK_FALSE(targetAt(ROW, "damage"));
    CHECK_FALSE(targetAt(ROW, "ammo"));

    setup.view->forget();
    drawFrames(setup.panel, 2);
    CHECK(targetAt(ROW, "damage"));
}

TEST_CASE("ItemStatsView: a typed value sets the stat of the item shown, and Reset, on a changed one only, puts it back")
{
    TestSetup setup;
    typeValue(setup.panel, "speed", "2.5");
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0] == std::pair<std::string, actions::ParamValues>{ areas::items::SET_STAT,
                               { { "stat", std::string("speed") }, { "item", RIFLE_FORM }, { "stack", 0 }, { "value", std::string("2.5") } } });

    CHECK_FALSE(targetAt(ui::RESET_TARGET, "speed"));
    pressTarget(setup.panel, ui::RESET_TARGET, "damage");
    REQUIRE(setup.runs.size() == 2);
    CHECK(setup.runs[1] == std::pair<std::string, actions::ParamValues>{ areas::items::RESET_STAT, { { "stat", std::string("damage") }, { "item", RIFLE_FORM }, { "stack", 0 } } });
}

TEST_CASE("ItemStatsView: a stat the item has only in hand takes no value")
{
    TestSetup setup;
    setup.panel.setSearchQuery("spread");
    drawFrames(setup.panel, 2);
    typeValue(setup.panel, "spreadLeast", "3");
    CHECK(setup.runs.empty());
    CHECK(setup.helpOf("spreadLeast").find("Read only") != std::string::npos);
}

TEST_CASE("ItemStatsView: the help line has the value from before, the shots a second, and that a record's change is every copy's")
{
    TestSetup setup;
    CHECK(setup.helpOf("damage").find("(It was 33)") != std::string::npos);
    CHECK(setup.helpOf("speed").find("It fires 5.0 shots a second now.") != std::string::npos);
    CHECK(setup.helpOf("speed").find("every copy") == std::string::npos);
    CHECK(setup.helpOf("ammo").find(".45 Round") != std::string::npos);

    setup.view->pick(1);
    drawFrames(setup.panel, 2);
    CHECK(setup.helpOf(ENERGY).find("Resistance, energy: How well it holds off damage of this type") != std::string::npos);
    CHECK(setup.helpOf(ENERGY).find("every copy") != std::string::npos);
}

TEST_CASE("ItemStatsView: a refused change stays with its row")
{
    TestSetup setup;
    setup.result = actions::ActionResult::refused("Not set: too much.");
    typeValue(setup.panel, "capacity", "7");
    CHECK(setup.helpOf("capacity").find("Not set: too much.") != std::string::npos);
}

TEST_CASE("ItemStatsView: the search finds the stats by name, and says how many")
{
    TestSetup setup;
    setup.panel.setSearchQuery("spread");
    drawFrames(setup.panel, 2);
    CHECK(targetAt(ROW, "spreadLeast"));
    CHECK_FALSE(targetAt(ROW, "damage"));
    CHECK(setup.view->search(search::SearchQuery("spread")) == 1);
}

TEST_CASE("ItemStatsView: with nothing carried the page has no row")
{
    TestSetup setup;
    setup.stacks.clear();
    setup.view->shown(false);
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt(ROW, "damage"));
    CHECK_FALSE(targetAt(ROW, "statsPage.item"));
}
