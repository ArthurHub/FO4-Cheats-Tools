#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/items/ItemActions.h"
#include "areas/items/ItemBrowserView.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"

using namespace cheats_tools;
using areas::items::ItemBrowserView;
using test_panel::drawFrame;
using test_panel::drawFrames;

namespace
{
    constexpr std::string_view ROW = "row";

    /**
     * The panel with Items » Browser only, over an index of three items of two plugins, whose Add records what it adds.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        items::ItemIndex index{ { { .name = "Fallout4.esm", .index = 0 }, { .name = "MyMod.esp", .index = 1 } },
            { { .id = "aid.chems", .type = items::ItemType::Aid } },
            { { .formId = 0x00023736, .plugin = 0, .type = items::ItemType::Aid, .groups = 1, .name = "Stimpak" },
                { .formId = 0x0004F46A, .plugin = 0, .type = items::ItemType::Weapon, .name = "Hunting Rifle" },
                { .formId = 0x01000800, .plugin = 1, .type = items::ItemType::Weapon, .name = "Laser Rifle" } } };
        bool loaded = true;
        std::vector<std::pair<actions::FormRef, int>> added;
        std::vector<std::string> addedEach;
        // where the last add was asked to put its items
        std::string to;
        std::vector<std::pair<areas::items::BrowserOption, bool>> options;
        std::shared_ptr<ItemBrowserView> view;

        /**
         * The panel over an index of its own in place of the three items.
         */
        explicit TestSetup(items::ItemIndex given)
            : TestSetup()
        {
            index = std::move(given);
        }

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<ItemBrowserView>(areas::items::ItemBrowserHost{ .index =
                                                                                        [this] {
                                                                                            return loaded ? &index : nullptr;
                                                                                        },
                .inventoryCount =
                    [](std::uint32_t) {
                        return 2;
                    },
                .stats = [](const std::uint32_t formId) -> std::optional<items::ItemStats> {
                    if (formId == 0x0004F46A) {
                        return items::ItemStats{ .damage = 33, .damages = { { .type = "energy", .amount = 10 } }, .ammo = ".308 Round", .weight = 9.6f, .value = 55 };
                    }
                    if (formId == 0x01000800) {
                        return items::ItemStats{ .damage = 0,
                            .damages = { { .type = "cryo", .amount = 30 } },
                            .ammo = "Fusion Cell",
                            .weight = 8.0f,
                            .value = 40,
                            .mods = { "Long Barrel", "Standard Sights" } };
                    }
                    return std::nullopt;
                },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        const auto count = std::get<int>(params.at("count"));
                        to = std::get<std::string>(params.at(areas::items::TO_PARAM));
                        if (actionId == areas::items::ADD) {
                            added.emplace_back(std::get<actions::FormRef>(params.at("item")), count);
                            onResult(actions::ActionResult::done("Added."));
                            return;
                        }
                        CHECK(actionId == areas::items::ADD_EACH);
                        addedEach.push_back(std::get<std::string>(params.at("source")) + "|" + std::get<std::string>(params.at("type")) + "|" +
                                            std::get<std::string>(params.at("query")) + "|" + std::to_string(std::get<int>(params.at("slot"))) + "|" + std::to_string(count));
                        onResult(actions::ActionResult::done("Added each."));
                    },
                .setOption =
                    [this](const areas::items::BrowserOption option, const bool on) {
                        options.emplace_back(option, on);
                    } });
            panel.setAreas({ { .id = "items", .pages = { { .id = "browser", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
        }

        /**
         * The names of the items the list shows.
         */
        std::vector<std::string> shownNames() const
        {
            std::vector<std::string> names;
            for (const auto place : view->shownItems()) {
                names.push_back(index.entries()[place].name);
            }
            return names;
        }
    };

    // biped slot masks, bit 0 is slot 30: a hat, an outfit, a chest piece
    constexpr std::uint32_t HAT_SLOTS = 1u << 0;
    constexpr std::uint32_t OUTFIT_SLOTS = 1u << 3;
    constexpr std::uint32_t CHEST_SLOTS = 1u << 11;

    /**
     * An index of armor in two groups, apparel and power armor, and a weapon in none.
     */
    items::ItemIndex armorIndex()
    {
        return { { { .name = "Fallout4.esm", .index = 0 } },
            { { .id = "armor.apparel", .type = items::ItemType::Armor }, { .id = "armor.power", .type = items::ItemType::Armor } },
            { { .formId = 0x00144F04, .plugin = 0, .type = items::ItemType::Armor, .groups = 0b01, .name = "Baseball Cap", .slots = HAT_SLOTS },
                { .formId = 0x001410EC, .plugin = 0, .type = items::ItemType::Armor, .groups = 0b01, .name = "Casual Outfit", .slots = OUTFIT_SLOTS },
                { .formId = 0x00154AC2, .plugin = 0, .type = items::ItemType::Armor, .groups = 0b10, .name = "T-45 Chest Piece", .slots = CHEST_SLOTS },
                { .formId = 0x0004F46A, .plugin = 0, .type = items::ItemType::Weapon, .name = "Hunting Rifle" } } };
    }

    /**
     * The middle of the Add button of a row the last frame drew: in the slider's value's place, before the slot at the
     * row's right.
     */
    ImVec2 addButtonOf(const std::string_view key)
    {
        for (const auto& target : controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                const controls::SliderLayout layout;
                const float slot = ui::look().controlHeight + ui::look().space2;
                return ImVec2(target.rect.Max.x - slot - layout.valueWidth * 0.5f, target.rect.GetCenter().y);
            }
        }
        FAIL("no row " << key);
        return {};
    }

    /**
     * The middle of the favorite star of a row the last frame drew, in the slot at the row's right.
     */
    ImVec2 starOf(const std::string_view key)
    {
        for (const auto& target : controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                return ImVec2(target.rect.Max.x - ui::look().controlHeight * 0.5f, target.rect.GetCenter().y);
            }
        }
        FAIL("no row " << key);
        return {};
    }
}

TEST_CASE("ItemBrowserView: lists the items of All plugins in name order, with From and Type above them")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    CHECK(setup.shownNames() == std::vector<std::string>{ "Hunting Rifle", "Laser Rifle", "Stimpak" });
    CHECK(test_panel::targetAt(ROW, "items.from"));
    CHECK(test_panel::targetAt(ROW, "items.type"));
    CHECK(test_panel::targetAt(ROW, "Fallout4.esm:0x4F46A"));
}

TEST_CASE("ItemBrowserView: a source and a type narrow the list")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    setup.view->setSource(*setup.index.sourceById("MyMod.esp"));
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Laser Rifle" });

    setup.view->setSource(0);
    setup.view->setFilter(*setup.index.filterById("aid.chems"));
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Stimpak" });
}

TEST_CASE("ItemBrowserView: the panel's search counts the items it finds, and opening the page shows them from every plugin and type")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    setup.view->setSource(*setup.index.sourceById("MyMod.esp"));
    setup.view->setFilter(*setup.index.filterById("aid.chems"));
    drawFrames(setup.panel, 2);

    setup.panel.setSearchQuery("rifle");
    setup.panel.openFrontPage();
    drawFrames(setup.panel, 1);
    REQUIRE(test_panel::pressTarget(setup.panel, "area", "items"));
    drawFrames(setup.panel, 2);

    CHECK(setup.view->source() == 0);
    CHECK(setup.view->filter() == 0);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Hunting Rifle", "Laser Rifle" });
}

TEST_CASE("ItemBrowserView: searched while it is shown, a press on its page in the results shows every plugin and type")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    setup.view->setSource(*setup.index.sourceById("MyMod.esp"));
    setup.view->setFilter(*setup.index.filterById("aid.chems"));
    drawFrames(setup.panel, 2);

    setup.panel.setSearchQuery("rifle");
    drawFrames(setup.panel, 2);
    // the press shows the page again, as a press on another page shows that one
    CHECK(test_panel::pressTarget(setup.panel, "page", "items.browser"));
    drawFrames(setup.panel, 2);

    CHECK(setup.view->source() == 0);
    CHECK(setup.view->filter() == 0);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Hunting Rifle", "Laser Rifle" });
}

TEST_CASE("ItemBrowserView: searched while it is shown, its filters stay, and the empty list counts the items every plugin and type have")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    setup.view->setFilter(*setup.index.filterById("aid.chems"));
    drawFrames(setup.panel, 2);

    setup.panel.setSearchQuery("rifle");
    drawFrames(setup.panel, 2);
    CHECK(setup.view->filter() == *setup.index.filterById("aid.chems"));
    CHECK(setup.shownNames().empty());
    CHECK(setup.view->matchesElsewhere() == 2);

    // a search nothing finds anywhere, and one the filters find, count nothing elsewhere
    setup.panel.setSearchQuery("nothing like it");
    drawFrames(setup.panel, 2);
    CHECK(setup.view->matchesElsewhere() == 0);
    setup.view->setFilter(0);
    setup.panel.setSearchQuery("rifle");
    drawFrames(setup.panel, 2);
    CHECK(setup.view->matchesElsewhere() == 0);
}

TEST_CASE("ItemBrowserView: a press on Add adds the slider's amount of the item")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    const auto at = addButtonOf("MyMod.esp:0x800");
    for (const bool pressed : { false, false, true, false, false }) {
        drawFrame(setup.panel, at, pressed);
    }

    REQUIRE(setup.added.size() == 1);
    CHECK(setup.added[0].first == actions::FormRef{ .plugin = "MyMod.esp", .localId = 0x800 });
    CHECK(setup.added[0].second == 1);
}

TEST_CASE("ItemBrowserView: the help line says the item's stats, then its count and plugin, then the mods it comes with, if any")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    test_panel::pointAt(setup.panel, ROW, "Fallout4.esm:0x4F46A");
    CHECK(setup.panel.helpLine().text().find("Damage 33 physical, 10 energy. Ammo: .308 Round. Weight 9.6, value 55. 2 in the inventory. From Fallout4.esm.") != std::string::npos);
    CHECK(setup.panel.helpLine().text().find(common::text("items.stats.mods").substr(0, 10)) == std::string::npos);
    test_panel::pointAt(setup.panel, ROW, "MyMod.esp:0x800");
    CHECK(setup.panel.helpLine().text().find("Damage 30 cryo. Ammo: Fusion Cell. Weight 8, value 40. 2 in the inventory. From MyMod.esp. Comes with Long Barrel, "
                                             "Standard Sights.") != std::string::npos);
}

TEST_CASE("ItemBrowserView: a long press on Add types an exact amount, and adds nothing as it is let go")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    const auto at = addButtonOf("Fallout4.esm:0x4F46A");
    drawFrame(setup.panel, at, false);
    drawFrame(setup.panel, at, false);
    // held past the long press, at 90 frames a second
    for (int frame = 0; frame < 60; ++frame) {
        drawFrame(setup.panel, at, true);
    }
    drawFrame(setup.panel, at, false);
    drawFrame(setup.panel, at, false);

    CHECK(setup.added.empty());
    // the exact amount's field is edited, on the framework's keyboard
    CHECK(controls::get().endTextEdit());
}

TEST_CASE("ItemBrowserView: before the game's data is loaded, it lists nothing")
{
    TestSetup setup;
    setup.loaded = false;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    CHECK(setup.view->shownItems().empty());
    CHECK_FALSE(test_panel::targetAt(ROW, "items.from"));
}

TEST_CASE("ItemBrowserView: Each of the n listed adds the amount of every listed item, by the list's source, type and query")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    setup.view->setFilter(*setup.index.filterById("weapons"));
    setup.panel.setSearchQuery("rifle");
    drawFrames(setup.panel, 3);

    const auto at = addButtonOf("items.each");
    for (const bool pressed : { false, false, true, false, false }) {
        drawFrame(setup.panel, at, pressed);
    }

    CHECK(setup.addedEach == std::vector<std::string>{ "all|weapons|rifle|0|1" });
}

TEST_CASE("ItemBrowserView: the Slot list shows while armor is chosen, keeps the armor worn in the slot, and Add each takes it")
{
    TestSetup setup(armorIndex());
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);
    CHECK_FALSE(test_panel::targetAt(ROW, "items.slot"));

    setup.view->setFilter(*setup.index.filterById("armor"));
    drawFrames(setup.panel, 2);
    REQUIRE(test_panel::targetAt(ROW, "items.slot"));

    // slot 30, the hat's
    setup.view->setSlot(1);
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Baseball Cap" });

    const auto at = addButtonOf("items.each");
    for (const bool pressed : { false, false, true, false, false }) {
        drawFrame(setup.panel, at, pressed);
    }
    CHECK(setup.addedEach == std::vector<std::string>{ "all|armor||30|1" });

    // a type that is not armor has no slot
    setup.view->setFilter(*setup.index.filterById("weapons"));
    drawFrames(setup.panel, 2);
    CHECK(setup.view->slot() == 0);
    CHECK_FALSE(test_panel::targetAt(ROW, "items.slot"));
}

TEST_CASE("ItemBrowserView: a press on a row's favorite star adds nothing")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    const auto star = starOf("MyMod.esp:0x800");
    for (const bool pressed : { false, false, true, false, false }) {
        drawFrame(setup.panel, star, pressed);
    }

    CHECK(setup.added.empty());
}

TEST_CASE("ItemBrowserView: the Type list leaves out the types the source has no items of")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    setup.view->setSource(*setup.index.sourceById("MyMod.esp"));
    drawFrames(setup.panel, 2);
    test_panel::pressTarget(setup.panel, ROW, "items.type");
    drawFrames(setup.panel, 2);

    CHECK(test_panel::targetAt("option", "All"));
    CHECK(test_panel::targetAt("option", "Weapons"));
    CHECK_FALSE(test_panel::targetAt("option", "Aid"));
}

TEST_CASE("ItemBrowserView: with Type All, a type with groups has a section of each under its own")
{
    TestSetup setup(armorIndex());
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);
    // the filters folded, for the room the sections need
    test_panel::pressTarget(setup.panel, ROW, "items.filters");
    drawFrames(setup.panel, 2);

    CHECK(test_panel::targetAt(ROW, "section:armor"));
    CHECK(test_panel::targetAt(ROW, "section:armor/armor.apparel"));
    // no third level under a group
    CHECK_FALSE(test_panel::targetAt(ROW, "section:armor/armor.apparel/hats"));

    // folded, so the rows under it come in sight
    test_panel::pressTarget(setup.panel, ROW, "section:armor/armor.apparel");
    drawFrames(setup.panel, 2);
    CHECK(test_panel::targetAt(ROW, "section:armor/armor.power"));
    // no group here is of weapons, so it has no sections under it
    CHECK(test_panel::targetAt(ROW, "section:weapons"));
    CHECK_FALSE(test_panel::targetAt(ROW, "section:weapons/other"));
}

TEST_CASE("ItemBrowserView: with a type chosen, an armor group has a section of each subgroup under its own")
{
    TestSetup setup(armorIndex());
    setup.panel.openPage(0, 0);
    setup.view->setFilter(*setup.index.filterById("armor"));
    drawFrames(setup.panel, 2);
    // the filters folded, as the Slot row under Type takes the room the sections need
    test_panel::pressTarget(setup.panel, ROW, "items.filters");
    drawFrames(setup.panel, 2);

    CHECK(test_panel::targetAt(ROW, "section:armor.apparel"));
    CHECK(test_panel::targetAt(ROW, "section:armor.apparel/hats"));
    CHECK(test_panel::targetAt(ROW, "section:armor.apparel/outfits"));
    CHECK_FALSE(test_panel::targetAt(ROW, "section:armor.apparel/eyewear"));
    CHECK_FALSE(test_panel::targetAt(ROW, "section:other"));
}

TEST_CASE("ItemBrowserView: with a group chosen, its subgroups are the sections")
{
    TestSetup setup(armorIndex());
    setup.panel.openPage(0, 0);
    setup.view->setFilter(*setup.index.filterById("armor.apparel"));
    drawFrames(setup.panel, 2);
    test_panel::pressTarget(setup.panel, ROW, "items.filters");
    drawFrames(setup.panel, 2);

    CHECK_FALSE(test_panel::targetAt(ROW, "section:armor.apparel"));
    CHECK(test_panel::targetAt(ROW, "section:armor.apparel/outfits"));
    CHECK(test_panel::targetAt(ROW, "section:armor.apparel/hats"));
}

TEST_CASE("ItemBrowserView: Options is folded at first, and its switch sets an option for the session")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);
    REQUIRE(test_panel::targetAt(ROW, "items.options"));
    CHECK_FALSE(test_panel::targetAt(ROW, "items.option.obtainableOnly"));

    test_panel::pressTarget(setup.panel, ROW, "items.options");
    drawFrames(setup.panel, 2);
    REQUIRE(test_panel::targetAt(ROW, "items.option.collapseSameNames"));
    REQUIRE(test_panel::targetAt(ROW, "items.option.pluginsByName"));

    // off as the index lists, so a press turns it on
    test_panel::pressTarget(setup.panel, ROW, "items.option.obtainableOnly");
    REQUIRE(setup.options.size() == 1);
    CHECK(setup.options[0].first == areas::items::BrowserOption::ObtainableOnly);
    CHECK(setup.options[0].second);

    test_panel::pressTarget(setup.panel, ROW, "items.option.pluginsByName");
    REQUIRE(setup.options.size() == 2);
    CHECK(setup.options[1].first == areas::items::BrowserOption::PluginsByName);
    CHECK(setup.options[1].second);
}

TEST_CASE("ItemBrowserView: Add to is the inventory at first, and where the player points once it is changed, for every Add")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);
    const auto pressAdd = [&setup](const std::string_view key) {
        const auto at = addButtonOf(key);
        for (const bool pressed : { false, false, true, false, false }) {
            drawFrame(setup.panel, at, pressed);
        }
    };

    pressAdd("MyMod.esp:0x800");
    CHECK(setup.to == areas::items::TO_INVENTORY);

    test_panel::pressName(setup.panel, "items.addTo");
    pressAdd("MyMod.esp:0x800");
    CHECK(setup.to == areas::items::TO_POINTED);
    pressAdd("items.each");
    REQUIRE(setup.addedEach.size() == 1);
    CHECK(setup.to == areas::items::TO_POINTED);
}
