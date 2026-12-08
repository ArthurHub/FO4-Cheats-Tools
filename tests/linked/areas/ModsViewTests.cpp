#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/items/ItemActions.h"
#include "areas/items/ModActions.h"
#include "areas/items/ModsView.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"

using namespace cheats_tools;
using areas::items::ModStack;
using areas::items::ModsView;
using cheats_tools::items::ItemType;
using test_panel::drawFrames;

namespace
{
    constexpr std::string_view ROW = "row";
    constexpr std::string_view BUTTON = "button";

    // the attach points and the target keywords
    constexpr std::uint32_t RECEIVER = 0x100;
    constexpr std::uint32_t BARREL = 0x101;
    constexpr std::uint32_t LEGENDARY = 0x103;
    constexpr std::uint32_t LINING = 0x104;
    constexpr std::uint32_t MA_RIFLE = 0x200;
    constexpr std::uint32_t MA_LEATHER = 0x202;
    // the mods
    constexpr std::uint32_t STANDARD_RECEIVER = 0x1001;
    constexpr std::uint32_t AUTOMATIC_RECEIVER = 0x1002;
    constexpr std::uint32_t SHORT_BARREL = 0x1004;
    constexpr std::uint32_t LONG_BARREL = 0x1005;
    constexpr std::uint32_t INSTIGATING = 0x1007;
    // the items
    constexpr std::uint32_t RIFLE = 0x000DF42E;
    constexpr std::uint32_t LEATHER_ARM = 0x0007B9C7;

    /**
     * A run of a row's action, as the page asked it.
     */
    struct Ran
    {
        std::string action;
        actions::ParamValues params;
    };

    /**
     * The panel with Items » Mods only, over a combat rifle's mods and legendary effects and a leather lining, and the
     * stacks of a held combat rifle, a worn leather arm, a second combat rifle carried, a molotov carried and a ring worn
     * that no mod fits; its runs recorded.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        cheats_tools::items::ModIndex index{ { { .name = "Fallout4.esm", .index = 0 } },
            { { .formId = RECEIVER, .editorId = "ap_gun_Receiver", .name = "Receiver" },
                { .formId = BARREL, .editorId = "ap_gun_Barrel" },
                { .formId = LEGENDARY, .editorId = "ap_Legendary" },
                { .formId = LINING, .editorId = "ap_armor_Lining", .name = "Misc" },
                { .formId = MA_RIFLE, .editorId = "ma_CombatRifle" },
                { .formId = MA_LEATHER, .editorId = "ma_armor_Leather_Arm" } },
            { { .formId = STANDARD_RECEIVER, .name = "Standard Receiver", .attachPoint = RECEIVER, .targetKeywords = { MA_RIFLE } },
                { .formId = AUTOMATIC_RECEIVER, .name = "Automatic Receiver", .attachPoint = RECEIVER, .targetKeywords = { MA_RIFLE }, .looseItem = 0x5002 },
                { .formId = SHORT_BARREL, .name = "Short Barrel", .attachPoint = BARREL, .targetKeywords = { MA_RIFLE } },
                { .formId = LONG_BARREL, .name = "Long Barrel", .attachPoint = BARREL, .targetKeywords = { MA_RIFLE }, .looseItem = 0x5005 },
                { .formId = INSTIGATING, .name = "Instigating", .attachPoint = LEGENDARY },
                { .formId = 0x1008, .kind = ItemType::Armor, .name = "Cavalier's", .attachPoint = LEGENDARY },
                { .formId = 0x100A, .kind = ItemType::Armor, .name = "Shadowed", .attachPoint = LINING, .targetKeywords = { MA_LEATHER } } } };
        std::vector<ModStack> stacks;
        std::vector<Ran> ran;
        // a run left pending, as the game makes it on a later frame, and its handler to finish it with
        bool pend = false;
        ui::RowResultHandler waiting;
        std::shared_ptr<ModsView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            const cheats_tools::items::ModTarget rifle{ .kind = ItemType::Weapon, .slots = { RECEIVER, BARREL, LEGENDARY }, .keywords = { MA_RIFLE } };
            auto held = rifle;
            held.attached = { STANDARD_RECEIVER, SHORT_BARREL };
            stacks = {
                { .formId = RIFLE,
                    .plugin = "Fallout4.esm",
                    .localId = RIFLE,
                    .name = "[CombatRifle] Combat Rifle | Short ",
                    .baseName = "[CombatRifle] Combat Rifle",
                    .equipped = true,
                    .target = held },
                { .formId = LEATHER_ARM,
                    .plugin = "Fallout4.esm",
                    .localId = LEATHER_ARM,
                    .name = "Leather Left Arm",
                    .baseName = "Leather Left Arm",
                    .bipedSlots = { 37 },
                    .equipped = true,
                    .target = { .kind = ItemType::Armor, .slots = { LINING, LEGENDARY }, .keywords = { MA_LEATHER } } },
                { .formId = 0x0010C3C6, .plugin = "Fallout4.esm", .localId = 0x10C3C6, .name = "Molotov Cocktail", .target = { .kind = ItemType::Weapon } },
                { .formId = RIFLE,
                    .plugin = "Fallout4.esm",
                    .localId = RIFLE,
                    .stack = 1,
                    .name = "[CombatRifle] Combat Rifle | Long",
                    .baseName = "[CombatRifle] Combat Rifle",
                    .target = rifle },
                { .formId = 0x0008925C, .plugin = "Fallout4.esm", .localId = 0x8925C, .name = "Wedding Ring", .equipped = true, .target = { .kind = ItemType::Armor } },
            };
            view = std::make_shared<ModsView>(areas::items::ModsHost{ .index = [this]() -> const cheats_tools::items::ModIndex* {
                                                                         return &index;
                                                                     },
                .stacks =
                    [this] {
                        return stacks;
                    },
                .formRef =
                    [](const std::uint32_t formId) {
                        return std::optional(actions::FormRef{ .plugin = "Fallout4.esm", .localId = formId });
                    },
                .itemName =
                    [](const std::string& name) {
                        return std::string(cheats_tools::items::withoutTag(name));
                    },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        ran.push_back({ .action = actionId, .params = params });
                        if (pend) {
                            waiting = onResult;
                            onResult(actions::ActionResult{ .status = actions::ResultStatus::Pending, .message = "Attaching." });
                            return;
                        }
                        onResult(actions::ActionResult::done("Done."));
                    } });
            panel.setAreas({ { .id = "items", .pages = { { .id = "mods", .view = view } } }, { .id = "developer", .pages = { { .id = "session" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        /**
         * The stacks read again on the next frame, as the page does every half second.
         */
        void readAgain()
        {
            view->shown(false);
            drawFrames(panel, 2);
        }
    };

    /**
     * Presses the Attach button of a mod's row the last frame drew: in the value's place, before the slot at the row's
     * right.
     */
    void pressAttach(TestSetup& setup, const std::string_view key)
    {
        ImRect rect;
        for (const auto& target : controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                rect = target.rect;
            }
        }
        REQUIRE(rect.GetWidth() > 0.0f);
        const controls::SliderLayout layout;
        const float slot = ui::look().controlHeight + ui::look().space2;
        const ImVec2 at(rect.Max.x - slot - layout.valueWidth * 0.5f, rect.GetCenter().y);
        for (const bool pressed : { false, false, true, false, false }) {
            test_panel::drawFrame(setup.panel, at, pressed);
        }
    }
}

TEST_CASE("ModsView: shows the held weapon's mods by slot, Legendary first, with the held, worn and carried items a mod fits to pick")
{
    TestSetup setup;

    REQUIRE(setup.view->item());
    CHECK(setup.view->item()->stack == 0);
    CHECK(setup.view->itemNames() == std::vector<std::string>{ "Combat Rifle | Short", "Leather Left Arm", "Combat Rifle | Long" });
    CHECK(setup.view->itemDetails() == std::vector<std::string>{ "held", "worn", "stack 2" });
    CHECK(setup.view->sectionNames() == std::vector<std::string>{ "Legendary", "Receiver", "Barrel" });
    CHECK(test_panel::targetAt(ROW, "items.mods.item"));
    CHECK(test_panel::targetAt(ROW, "Fallout4.esm:0x1002"));
    CHECK(test_panel::targetAt(BUTTON, "Fallout4.esm:0x1005/Add loose"));
}

TEST_CASE("ModsView: Attach runs on the item shown, Add loose adds the loose item, and the attached mod's Attach does nothing")
{
    TestSetup setup;

    pressAttach(setup, "Fallout4.esm:0x1002");
    REQUIRE(setup.ran.size() == 1);
    CHECK(setup.ran[0].action == areas::items::ATTACH_MOD);
    CHECK(std::get<actions::FormRef>(setup.ran[0].params.at("mod")) == actions::FormRef{ .plugin = "Fallout4.esm", .localId = AUTOMATIC_RECEIVER });
    CHECK(std::get<actions::FormRef>(setup.ran[0].params.at("item")) == actions::FormRef{ .plugin = "Fallout4.esm", .localId = RIFLE });
    CHECK(std::get<int>(setup.ran[0].params.at("stack")) == 0);

    test_panel::pressTarget(setup.panel, BUTTON, "Fallout4.esm:0x1005/Add loose");
    REQUIRE(setup.ran.size() == 2);
    CHECK(setup.ran[1].action == areas::items::ADD);
    CHECK(std::get<actions::FormRef>(setup.ran[1].params.at("item")) == actions::FormRef{ .plugin = "Fallout4.esm", .localId = 0x5005 });

    pressAttach(setup, "Fallout4.esm:0x1001");
    CHECK(setup.ran.size() == 2);
}

TEST_CASE("ModsView: the attached legendary effect has Remove, which runs on the item shown")
{
    TestSetup setup;
    setup.stacks[0].target.attached.push_back(INSTIGATING);
    setup.stacks[0].legendary = INSTIGATING;
    setup.readAgain();

    test_panel::pressTarget(setup.panel, BUTTON, "Fallout4.esm:0x1007/Remove");
    REQUIRE(setup.ran.size() == 1);
    CHECK(setup.ran[0].action == areas::items::REMOVE_LEGENDARY);
    CHECK(std::get<int>(setup.ran[0].params.at("stack")) == 0);
}

TEST_CASE("ModsView: the item picked stays while it is carried, and the held weapon comes back once it is not")
{
    TestSetup setup;

    setup.view->pick(2);
    drawFrames(setup.panel, 2);
    REQUIRE(setup.view->item());
    CHECK(setup.view->item()->stack == 1);
    pressAttach(setup, "Fallout4.esm:0x1005");
    REQUIRE(setup.ran.size() == 1);
    CHECK(std::get<int>(setup.ran[0].params.at("stack")) == 1);

    setup.stacks.erase(setup.stacks.begin() + 3);
    setup.readAgain();
    REQUIRE(setup.view->item());
    CHECK(setup.view->item()->stack == 0);
    CHECK(setup.view->item()->equipped);
}

TEST_CASE("ModsView: a search counts and shows the mods of the item that match, in the slots it finds them in")
{
    TestSetup setup;

    CHECK(setup.view->search(search::SearchQuery("long")) == 1);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->sectionNames() == std::vector<std::string>{ "Barrel" });
    CHECK(setup.view->search(search::SearchQuery("")) == 0);
}

TEST_CASE("ModsView: with no item the Item list is empty and nothing is listed")
{
    TestSetup setup;
    setup.stacks.clear();
    setup.readAgain();

    CHECK_FALSE(setup.view->item());
    CHECK(setup.view->itemNames().empty());
    CHECK(setup.view->sectionNames().empty());
}

TEST_CASE("ModsView: while an attach waits for the game, the item shown stays, as the game unequips and equips it again on the way")
{
    TestSetup setup;
    setup.pend = true;

    pressAttach(setup, "Fallout4.esm:0x1002");
    REQUIRE(setup.waiting);
    setup.stacks[0].equipped = false;
    setup.readAgain();
    REQUIRE(setup.view->item());
    CHECK(setup.view->item()->formId == RIFLE);
    CHECK(setup.view->item()->equipped);

    setup.stacks[0].equipped = true;
    setup.stacks[0].target.attached = { AUTOMATIC_RECEIVER, SHORT_BARREL };
    setup.waiting(actions::ActionResult::done("Attached."));
    drawFrames(setup.panel, 2);
    REQUIRE(setup.view->item());
    CHECK(setup.view->item()->target.attached.front() == AUTOMATIC_RECEIVER);
}
