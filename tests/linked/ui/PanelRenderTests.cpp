#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>

#include <imgui_internal.h>

#include "../areas/SampleCells.h"
#include "../strings/TestTexts.h"
#include "Resources.h"
#include "TestPanel.h"
#include "TestRender.h"
#include "actors/NpcIndex.h"
#include "areas/ActorValueEdits.h"
#include "areas/Areas.h"
#include "areas/ValuesView.h"
#include "areas/actors/CompanionsFile.h"
#include "areas/actors/CompanionsView.h"
#include "areas/actors/NpcSpawnView.h"
#include "areas/actors/SpawnedView.h"
#include "areas/actors/VendorsFile.h"
#include "areas/actors/VendorsView.h"
#include "areas/conditions/ConditionsPageView.h"
#include "areas/conditions/ConditionsView.h"
#include "areas/developer/CheckpointsView.h"
#include "areas/developer/SavesView.h"
#include "areas/developer/SessionActions.h"
#include "areas/developer/changes/ChangesView.h"
#include "areas/developer/console/CommandTable.h"
#include "areas/developer/console/ConsoleView.h"
#include "areas/developer/console/FormIndex.h"
#include "areas/developer/debugviews/DamageView.h"
#include "areas/developer/events/EventsActions.h"
#include "areas/developer/events/EventsView.h"
#include "areas/developer/lists/ListActions.h"
#include "areas/developer/lists/ListPageView.h"
#include "areas/developer/lists/ListsView.h"
#include "areas/developer/settings/GameValues.h"
#include "areas/developer/settings/SettingsView.h"
#include "areas/developer/sounds/SoundActions.h"
#include "areas/effects/EffectsView.h"
#include "areas/favorites/FavoriteActions.h"
#include "areas/favorites/FavoritesView.h"
#include "areas/items/ItemBrowserView.h"
#include "areas/items/ItemStatsView.h"
#include "areas/items/KitsView.h"
#include "areas/items/ModsView.h"
#include "areas/items/PowerArmorView.h"
#include "areas/navigation/BookmarksView.h"
#include "areas/navigation/CellsView.h"
#include "areas/navigation/MapMarkersView.h"
#include "areas/navigation/TestCellsView.h"
#include "areas/player/PerksView.h"
#include "areas/player/ReputationActions.h"
#include "areas/player/ReputationView.h"
#include "areas/target/FactionsView.h"
#include "areas/target/IdleActions.h"
#include "areas/target/InspectView.h"
#include "areas/target/InventoryView.h"
#include "areas/target/NearbyView.h"
#include "areas/target/TargetBar.h"
#include "areas/world/Objects.h"
#include "areas/world/ObjectsView.h"
#include "areas/world/QuestPageView.h"
#include "areas/world/QuestsView.h"
#include "areas/world/WeatherView.h"
#include "areas/world/WorkshopsView.h"
#include "core/common/CommonUtils.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Sliders.h"
#include "favorites/FavoritesFile.h"
#include "player/PerkChart.h"
#include "ui/FavoriteStars.h"
#include "ui/Rows.h"

// The panel drawn without the game and saved as an image, to look at a change of the UI against the design system's
// previews before it is tried in the headset. They check nothing, so they are not run with the other tests. Run them
// by their tag:
//     CheatsToolsFO4VR_linked_tests "[.render]"
// Each says where its image is, a .bmp file in the build folder.

using namespace cheats_tools;

namespace
{
    /**
     * Items » Browser as the design's preview has it: Fallout4.esm's weapons, the panel's other areas after it.
     */
    struct BrowserSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        items::ItemIndex index{ { { .name = "Fallout4.esm", .index = 0 }, { .name = "DLCRobot.esm", .index = 1 } },
            { { .id = "weapons.ballistic", .type = items::ItemType::Weapon }, { .id = "weapons.energy", .type = items::ItemType::Weapon } },
            { { .formId = 0x00004822, .plugin = 0, .type = items::ItemType::Weapon, .groups = 1, .name = "10mm Pistol" },
                { .formId = 0x000DF42E, .plugin = 0, .type = items::ItemType::Weapon, .groups = 1, .name = "Combat Rifle" },
                { .formId = 0x0014831C, .plugin = 0, .type = items::ItemType::Weapon, .groups = 1, .name = "Combat Shotgun" },
                { .formId = 0x000D1EB0, .plugin = 0, .type = items::ItemType::Weapon, .groups = 1, .name = "Gauss Rifle" },
                { .formId = 0x0001DACF, .plugin = 0, .type = items::ItemType::Weapon, .groups = 2, .name = "Laser Musket" },
                { .formId = 0x0001F669, .plugin = 0, .type = items::ItemType::Weapon, .groups = 1, .name = "Minigun" },
                { .formId = 0x000E27BC, .plugin = 0, .type = items::ItemType::Weapon, .groups = 2, .name = "Gatling Laser" },
                { .formId = 0x00023736, .plugin = 0, .type = items::ItemType::Aid, .name = "Stimpak" },
                { .formId = 0x01000800, .plugin = 1, .type = items::ItemType::Weapon, .groups = 2, .name = "Tesla Rifle" } } };
        // false while a worker still reads the items, so the host gives none
        bool read = true;
        std::shared_ptr<areas::items::ItemBrowserView> view;

        BrowserSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<areas::items::ItemBrowserView>(areas::items::ItemBrowserHost{ .index =
                                                                                                      [this] {
                                                                                                          return read ? &index : nullptr;
                                                                                                      },
                .inventoryCount =
                    [](std::uint32_t) {
                        return 0;
                    },
                // the Combat Rifle's and the Laser Musket's, as the game reads their records
                .stats = [](const std::uint32_t formId) -> std::optional<items::ItemStats> {
                    if (formId == 0x000DF42E) {
                        return items::ItemStats{ .damage = 33,
                            .ammo = ".45 Round",
                            .weight = 7.0f,
                            .value = 75,
                            .mods = { "Standard Receiver", "Short Stock", "Short Barrel", "Standard Magazine", "Standard Sights", "No Muzzle" } };
                    }
                    if (formId == 0x0001DACF) {
                        return items::ItemStats{ .damage = 0,
                            .damages = { { .type = "energy", .amount = 30 } },
                            .ammo = "Fusion Cell",
                            .weight = 8.0f,
                            .value = 40,
                            .mods = { "Range offset for Shotguns", "Standard Capacitor", "Short Stock", "Extended Short Barrel", "Standard Sights", "No Muzzle" } };
                    }
                    return std::nullopt;
                },
                .run =
                    [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler& onResult) {
                        onResult(actions::ActionResult::done("Added 1 10mm Pistol, with 60 10mm Round. You have 1."));
                    } });
            panel.setAreas({ { .id = "items", .pages = { { .id = "browser", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            view->setSource(*index.sourceById("Fallout4.esm"));
            view->setFilter(*index.filterById("weapons"));
            test_panel::drawFrames(panel, 3);
        }
    };
}

TEST_CASE("Panel render: Items » Browser, the ray on a row", "[.render]")
{
    BrowserSetup setup;
    const auto at = test_panel::targetAt("row", "Fallout4.esm:0x4822");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("items-browser"));
}

TEST_CASE("Panel render: Items » Browser while a worker still reads the items", "[.render]")
{
    BrowserSetup setup;
    setup.read = false;
    test_panel::drawFrames(setup.panel, 3);
    WARN("Saved " << test_render::saveRender("items-browser-reading"));
}

TEST_CASE("Panel render: Items » Browser, the ray on an energy weapon whose stats fill the help line", "[.render]")
{
    BrowserSetup setup;
    setup.view->setFilter(*setup.index.filterById("weapons.energy"));
    test_panel::drawFrames(setup.panel, 3);
    test_panel::pointAt(setup.panel, "row", "Fallout4.esm:0x1DACF");
    WARN("Saved " << test_render::saveRender("items-browser-stats"));
}

TEST_CASE("Panel render: the title bar with Settings, the ray on it", "[.render]")
{
    BrowserSetup setup;
    setup.panel.setActions({ .minimize =
                                 [] {
                                 },
        .close =
            [] {
            },
        .openSettings =
            [] {
            } });
    test_panel::drawFrames(setup.panel, 2);
    const auto at = test_panel::targetAt("titleButton", "Settings");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("title-bar-settings"));
}

TEST_CASE("Panel render: Items » Browser, 10mm Pistol × 1 kept, the ray on Combat Rifle's star", "[.render]")
{
    BrowserSetup setup;
    setup.registry.add({ .id = "items.add",
        .actionClass = actions::ActionClass::Persistent,
        .params = { { .name = "item", .type = actions::ParamType::Form }, { .name = "count", .type = actions::ParamType::Int, .defaultValue = actions::Value(1) } },
        .run = [](const actions::Params&) {
            return actions::ActionResult::done("Added.");
        } });
    favorites::FavoritesStore store{ [] {
                                        return favorites::FavoritesRead{
                                            .favorites = { { .action = "items.add",
                                                .params = { { "item", actions::FormRef{ .plugin = "Fallout4.esm", .localId = 0x004822 } }, { "count", 1 } } } }
                                        };
                                    },
        favorites::ReadOn::Caller };
    ui::FavoriteStars stars{ setup.registry, [&store] {
                                return &store;
                            } };
    ui::setFavoriteStars(&stars);
    // the filters folded, so both rows are in sight
    test_panel::pressTarget(setup.panel, "row", "items.filters");
    test_panel::drawFrames(setup.panel, 2);
    const auto at = test_panel::targetAt(ui::STAR_TARGET, "Fallout4.esm:0xDF42E");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("items-browser-stars"));
    ui::setFavoriteStars(nullptr);
}

TEST_CASE("Panel render: Items » Browser, the Type list open", "[.render]")
{
    BrowserSetup setup;
    test_panel::pressTarget(setup.panel, "row", "items.type");
    test_panel::drawFrames(setup.panel, 2);
    WARN("Saved " << test_render::saveRender("items-browser-type-list"));
}

TEST_CASE("Panel render: Items » Browser, the From list open", "[.render]")
{
    BrowserSetup setup;
    test_panel::pressTarget(setup.panel, "row", "items.from");
    test_panel::drawFrames(setup.panel, 2);
    WARN("Saved " << test_render::saveRender("items-browser-from-list"));
}

namespace
{
    /**
     * Fallout4.esm's armor for the Slot list: hats in 30 and 46, glasses in 47, outfits in 33 and the under-armor
     * slots, a chest piece in 41, and a ring in 51.
     */
    items::ItemIndex slotIndex()
    {
        constexpr auto bit = [](const int slot) {
            return 1u << (slot - items::FIRST_BIPED_SLOT);
        };
        const std::uint32_t outfit = bit(33) | bit(36) | bit(37) | bit(38) | bit(39) | bit(40);
        return { { { .name = "Fallout4.esm", .index = 0 } },
            {},
            { { .formId = 0x00144F04, .plugin = 0, .type = items::ItemType::Armor, .name = "Baseball Cap", .slots = bit(30) | bit(46) },
                { .formId = 0x0010DCD2, .plugin = 0, .type = items::ItemType::Armor, .name = "Fedora", .slots = bit(30) | bit(46) },
                { .formId = 0x00183EBA, .plugin = 0, .type = items::ItemType::Armor, .name = "Eyeglasses", .slots = bit(47) },
                { .formId = 0x0011D2EF, .plugin = 0, .type = items::ItemType::Armor, .name = "Sunglasses", .slots = bit(47) },
                { .formId = 0x001410EC, .plugin = 0, .type = items::ItemType::Armor, .name = "Casual Outfit", .slots = outfit },
                { .formId = 0x0011F28A, .plugin = 0, .type = items::ItemType::Armor, .name = "Vault 111 Jumpsuit", .slots = outfit },
                { .formId = 0x0013D836, .plugin = 0, .type = items::ItemType::Armor, .name = "Combat Armor Chest Piece", .slots = bit(41) },
                { .formId = 0x0003F2F5, .plugin = 0, .type = items::ItemType::Armor, .name = "Wedding Ring", .slots = bit(51) } } };
    }
}

TEST_CASE("Panel render: Items » Browser, Armor in slot 47 Eyes, the Slot list open", "[.render]")
{
    BrowserSetup setup;
    setup.index = slotIndex();
    setup.view->setFilter(*setup.index.filterById("armor"));
    setup.view->setSlot(47 - items::FIRST_BIPED_SLOT + 1);
    test_panel::drawFrames(setup.panel, 2);
    WARN("Saved " << test_render::saveRender("items-browser-slot"));
    test_panel::pressTarget(setup.panel, "row", "items.slot");
    test_panel::drawFrames(setup.panel, 2);
    WARN("Saved " << test_render::saveRender("items-browser-slot-list"));
}

TEST_CASE("Panel render: Items » Browser, plugins by name, the From list open", "[.render]")
{
    BrowserSetup setup;
    setup.index.setOptions({ .pluginsByName = true });
    test_panel::drawFrames(setup.panel, 2);
    test_panel::pressTarget(setup.panel, "row", "items.from");
    test_panel::drawFrames(setup.panel, 2);
    WARN("Saved " << test_render::saveRender("items-browser-from-by-name"));
}

TEST_CASE("Panel render: Items » Browser, Options open, the ray on Plugins by name", "[.render]")
{
    BrowserSetup setup;
    setup.index.setOptions({ .pluginsByName = true });
    test_panel::drawFrames(setup.panel, 2);
    test_panel::pressTarget(setup.panel, "row", "items.options");
    test_panel::drawFrames(setup.panel, 2);
    const auto at = test_panel::targetAt("row", "items.option.pluginsByName");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("items-browser-options"));
}

TEST_CASE("Panel render: Items » Browser by group, one section folded, the ray on Each of the n listed", "[.render]")
{
    BrowserSetup setup;
    test_panel::pressTarget(setup.panel, "row", "section:weapons.ballistic");
    const auto at = test_panel::targetAt("row", "items.each");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("items-browser-folded"));
}

namespace
{
    /**
     * Developer » Console as the design's preview has it: a few commands and their output, a selected reference, three
     * shortcuts in a file of the test's own, and a few of the load order's items, as Fallout 4 VR's records name them.
     */
    struct ConsoleSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        f4cf::game::ConsoleLines lines;
        std::filesystem::path file = std::filesystem::temp_directory_path() / "CheatsToolsFO4VR_PanelRenderTests_shortcuts.toml";
        // the game's commands the design's preview shows, as Fallout 4 VR's tables have them
        areas::developer::console::CommandTable commands{ { { .name = "Abs", .params = { { .name = "Float", .type = 2 } } },
            { .name = "AcceptLegalDoc", .shortName = "acceptlegaldoc", .params = { { .name = "Integer", .type = 1 } }, .console = true },
            { .name = "Activate",
                .params = { { .name = "ObjectReferenceID", .type = 4, .optional = true }, { .name = "Integer (Optional)", .type = 1, .optional = true } },
                .referenceFunction = true },
            { .name = "Actors", .shortName = "Actors", .help = "Toggle Actor Info", .console = true },
            { .name = "AddAchievement", .params = { { .name = "Integer", .type = 1 } } },
            { .name = "ToggleGrass", .shortName = "TG", .help = "Toggle grass display.", .console = true },
            { .name = "ToggleGamePause", .shortName = "tgp", .help = "Toggles game pause state", .console = true },
            { .name = "ToggleGodMode", .shortName = "TGM", .help = "Toggle God mode", .console = true },
            { .name = "ToggleGrassUpdate", .shortName = "TGU", .console = true },
            { .name = "ToggleGUIOverlay", .shortName = "TGO", .help = "Toggles the graphical overlay", .console = true },
            { .name = "ExitGame", .shortName = "exit" },
            { .name = "GetCombatGroupMemberCount", .shortName = "gcgmc", .referenceFunction = true },
            { .name = "GetGameSetting", .shortName = "GetGS", .params = { { .name = "String", .type = 0 } } },
            { .name = "SetPos", .params = { { .name = "Axis", .type = 8 }, { .name = "Float", .type = 2 } }, .referenceFunction = true },
            { .name = "DebugCombat",
                .shortName = "dc",
                .help = "Debugs combat systems",
                .params = std::vector<areas::developer::console::CommandParam>(10, { .name = "String (Optional)", .type = 0, .optional = true }),
                .console = true },
            { .name = "GetCombatAudioDetection", .shortName = "adcombat", .referenceFunction = true },
            { .name = "GetCombatState", .referenceFunction = true },
            { .name = "GetCombatTarget", .referenceFunction = true },
            { .name = "GetCombatTargetHasKeyword", .shortName = "gcthk", .params = { { .name = "Keyword", .type = 59 } }, .referenceFunction = true },
            { .name = "GetCombatVisualDetection", .shortName = "vdcombat", .referenceFunction = true },
            { .name = "GetFactionCombatReaction", .params = { { .name = "Faction", .type = 17 }, { .name = "Faction", .type = 17 } } } } };
        areas::developer::console::FormIndex forms;
        std::shared_ptr<areas::developer::console::ConsoleView> view;

        ConsoleSetup()
        {
            test_texts::loadEnglish();
            using areas::developer::console::ParamKind;
            for (const auto& [formId, name, editorId, plugin] :
                std::initializer_list<std::tuple<std::uint32_t, const char*, const char*, const char*>>{ { 0x00023736, "Stimpak", "Stimpak", "Fallout4.esm" },
                    { 0x000628EF, "Stingwing Barb", "StingwingBarb", "Fallout4.esm" },
                    { 0x00046945, "Stingwing Filet", "steakStingwing", "Fallout4.esm" },
                    { 0x25000F9A, "Stimpak", "VRD_StimPakA", "VirtualChems.esp" },
                    { 0x00249F8D, "Herbal Stimulant", "HC_Herbal_Stimulant", "Fallout4.esm" },
                    { 0x000330FE, "Iguana On A Stick", "IguanaStick", "Fallout4.esm" },
                    { 0x0021681D, "Institute Bottled Water", "WaterInstitute", "Fallout4.esm" },
                    { 0x0021681E, "Institute Food Packet", "FoodPackInstitute", "Fallout4.esm" },
                    { 0x000366BB, "Squirrel On A Stick", "SquirrelStick", "Fallout4.esm" },
                    { 0x0011E7B9, "Institute Lab Coat", "Clothes_InstituteLabCoat", "Fallout4.esm" },
                    { 0x00042E5C, "Mentats", "Mentats", "Fallout4.esm" } }) {
                forms.add(ParamKind::Item, { .formId = formId, .name = name, .editorId = editorId, .plugin = plugin });
            }
            forms.sort();
            std::ofstream(file) << "[[shortcut]]\nname = \"Combat AI on/off\"\ncommands = [\"tcai\"]\n"
                                   "[[shortcut]]\nname = \"Add 1000 caps\"\ncommands = [\"player.additem f 1000\"]\n"
                                   "[[shortcut]]\nname = \"Kill selected\"\ncommands = [\"kill\"]\n"
                                   "[[shortcut]]\nname = \"God mode\"\ncommands = [\"tgm\"]\n";
            for (const auto* line : { "Fallout 4 VR console",
                     "God Mode ON",
                     "Caps added to player (1000)",
                     "Loading area...",
                     "Raider Waster (FF001B2F) selected",
                     "Raider Waster killed",
                     "Item 'healht' not found for parameter Actor Value.",
                     "Compiled script not saved!",
                     "Collision -> Off" }) {
                lines.add(std::string(line) + "\n");
            }
            view = std::make_shared<areas::developer::console::ConsoleView>(areas::developer::console::ConsoleViewHost{ .startCapture =
                                                                                                                            [] {
                                                                                                                                return true;
                                                                                                                            },
                .selectedReference =
                    [] {
                        return std::string("Raider Waster (0xFF001B2F)");
                    },
                .run =
                    [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler& onResult) {
                        onResult(actions::ActionResult::done("Ran."));
                    },
                .lines = &lines,
                .shortcutsFile = file,
                .commands = [this]() -> const areas::developer::console::CommandTable& {
                    return commands;
                },
                .endSearch =
                    [this] {
                        panel.setSearchQuery({});
                    },
                .forms =
                    [this](const ParamKind kind, const std::string_view typed) {
                        using namespace areas::developer::console;
                        std::vector<Offer> offers;
                        for (const auto* entry : forms.match(kind, typed, FORM_OFFERS, true)) {
                            offers.push_back(
                                { .kind = OfferKind::Form, .text = formIdText(entry->formId), .name = entry->name, .editorId = entry->editorId, .plugin = entry->plugin });
                        }
                        return offers;
                    } });
            panel.setAreas({ { .id = "developer", .pages = { { .id = "console", .view = view } } } });
            panel.openPage(0, 0);
            view->setCommandLine("player.placeatme 1a2b3 5");
            test_panel::drawFrames(panel, 3);
        }

        /**
         * The command line edited with a text, as typed, and the frames its offers are found and drawn in.
         */
        void edit(const std::string& text)
        {
            view->editCommandLine(text);
            test_panel::drawFrames(panel, 4);
        }

        ~ConsoleSetup()
        {
            std::filesystem::remove(file);
        }
    };
}

TEST_CASE("Panel render: Developer » Console, the shortcuts folded, the ray on the command line", "[.render]")
{
    ConsoleSetup setup;
    const auto at = test_panel::targetAt("row", "console.commandLine");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("console"));
}

TEST_CASE("Panel render: Developer » Console, the shortcuts open, the ray on one", "[.render]")
{
    ConsoleSetup setup;
    test_panel::pressTarget(setup.panel, "row", "console.shortcuts");
    test_panel::drawFrames(setup.panel, 2);
    const auto at = test_panel::targetAt("row", "shortcut:Kill selected");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("console-shortcuts"));
}

TEST_CASE("Panel render: Developer » Console, the command line edited empty: the usage line's hint, the recent commands, then every command", "[.render]")
{
    ConsoleSetup setup;
    for (const auto* command : { "tgm", "coc QASmoke", "player.additem f 1000" }) {
        setup.view->setCommandLine(command);
        setup.view->runCommandLine();
    }
    setup.edit("");
    WARN("Saved " << test_render::saveRender("console-offers"));
}

TEST_CASE("Panel render: Developer » Console, a name typed: the commands it finds, the ray on one and its usage", "[.render]")
{
    ConsoleSetup setup;
    setup.edit("tg");
    const auto at = test_panel::targetAt("row", "offer:ToggleGodMode");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("console-offers-typed"));
}

TEST_CASE("Panel render: Developer » Console, a parameter typed: the usage line over the output, the parameter typed in green", "[.render]")
{
    ConsoleSetup setup;
    setup.edit("player.setpos z 1");
    WARN("Saved " << test_render::saveRender("console-usage"));
}

TEST_CASE("Panel render: Developer » Console, a name the game lacks: the usage line says so over the output", "[.render]")
{
    ConsoleSetup setup;
    setup.edit("tgmx");
    WARN("Saved " << test_render::saveRender("console-usage-unknown"));
}

TEST_CASE("Panel render: Developer » Console, Keep under the ray with the line empty: it keeps the last command run", "[.render]")
{
    ConsoleSetup setup;
    setup.view->setCommandLine("tcl");
    setup.view->runCommandLine();
    test_panel::drawFrames(setup.panel, 2);
    const auto at = test_panel::targetAt("button", common::text("console.keep"));
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("console-keep"));
}

TEST_CASE("Panel render: Developer » Console, an offer selected with Ctrl+Down on a physical keyboard: focused, its usage on the line", "[.render]")
{
    ConsoleSetup setup;
    setup.edit("tg");
    auto& io = ImGui::GetIO();
    for (int press = 0; press < 3; ++press) {
        io.AddKeyEvent(ImGuiMod_Ctrl, true);
        io.AddKeyEvent(ImGuiKey_DownArrow, true);
        test_panel::drawFrames(setup.panel, 1);
        io.AddKeyEvent(ImGuiKey_DownArrow, false);
        io.AddKeyEvent(ImGuiMod_Ctrl, false);
        test_panel::drawFrames(setup.panel, 1);
    }
    test_panel::drawFrames(setup.panel, 2);
    REQUIRE(setup.view->offerSelected() == 2);
    WARN("Saved " << test_render::saveRender("console-offers-selected"));
}

TEST_CASE("Panel render: Developer » Console filtered by the panel's search: the game's commands it finds, the ray on one", "[.render]")
{
    ConsoleSetup setup;
    setup.panel.setSearchQuery("combat");
    test_panel::drawFrames(setup.panel, 3);
    const auto at = test_panel::targetAt("row", "found:GetCombatState");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("console-search"));
}

TEST_CASE("Panel render: Developer » Console, an item's letters typed after AddItem: the forms they find, the ray on one", "[.render]")
{
    ConsoleSetup setup;
    // AddItem as the game's script functions give it, the setup's commands otherwise
    setup.commands = areas::developer::console::CommandTable({ { .name = "AddItem",
        .params = { { .name = "ObjectID", .type = 53 }, { .name = "Count", .type = 1, .optional = true }, { .name = "Flag (Optional)", .type = 1, .optional = true } } } });
    setup.edit("player.additem sti");
    const auto at = test_panel::targetAt("row", "offer:00023736");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("console-forms"));
}

namespace
{
    /**
     * Player, World and Developer, as the area list beside the front page, god mode's switch on Player's Cheats page.
     */
    std::vector<ui::Area> frontPageAreas()
    {
        return { { .id = "player", .pages = { { .id = "cheats", .rows = { { .actionId = "player.godMode" } } }, { .id = "character" } } },
            { .id = "world", .pages = { { .id = "time" }, { .id = "difficulty" } } },
            { .id = "developer", .pages = { { .id = "console" } } } };
    }

    /**
     * The front page's Spawned this session over the tracker's spawns, as the Actors area gives it to the panel.
     */
    void addSpawned(ui::ToolPanel& panel, actions::SessionTracker& tracker)
    {
        panel.addFrontPageView(std::make_shared<areas::actors::SpawnedView>(areas::actors::SpawnedHost{ .spawns = [&tracker]() -> const std::vector<actors::Spawn>& {
            return tracker.spawns().spawns();
        } }));
    }
}

TEST_CASE("Panel render: the front page, god mode on and the weather held, the ray on Release", "[.render]")
{
    test_panel::PanelContext context;
    test_texts::loadEnglish();
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    bool godMode = false;
    bool held = false;
    const auto temporary = [](const std::string& id, bool& on) {
        return actions::Action{ .id = id,
            .actionClass = actions::ActionClass::Temporary,
            .params = { { .name = "on", .type = actions::ParamType::Bool } },
            .run =
                [&on](const actions::Params& params) {
                    on = params.getBool("on");
                    return actions::ActionResult::done("Done.");
                },
            .isOn =
                [&on] {
                    return on;
                },
            .turnOff =
                [&on] {
                    on = false;
                    return actions::ActionResult::done("Done.");
                } };
    };
    registry.add(temporary("player.godMode", godMode));
    auto hold = temporary("world.holdWeather", held);
    hold.onName = [] {
        return common::formatText("world.weather.heldName", "CommonwealthRadstorm");
    };
    hold.isOverride = true;
    registry.add(std::move(hold));
    addSpawned(panel, tracker);
    panel.setAreas(frontPageAreas());
    registry.run("player.godMode", { { "on", true } });
    registry.run("world.holdWeather", { { "on", true } });
    test_panel::drawFrames(panel, 2);
    const auto at = test_panel::targetAt("row", "world.holdWeather");
    REQUIRE(at);
    for (int i = 0; i < 3; ++i) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("front-page-on-now"));
}

TEST_CASE("Panel render: the front page after a load, the ray on what it turned off", "[.render]")
{
    test_panel::PanelContext context;
    test_texts::loadEnglish();
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    std::map<std::string, bool> on;
    for (const char* id : { "player.godMode", "player.infiniteAmmo", "debug.names" }) {
        registry.add({ .id = id,
            .actionClass = actions::ActionClass::Temporary,
            .params = { { .name = "on", .type = actions::ParamType::Bool } },
            .run =
                [&on, id](const actions::Params& params) {
                    on[id] = params.getBool("on");
                    return actions::ActionResult::done("Done.");
                },
            .isOn =
                [&on, id] {
                    return on[id];
                },
            .turnOff =
                [&on, id] {
                    on[id] = false;
                    return actions::ActionResult::done("Done.");
                } });
        registry.run(id, { { "on", true } });
    }
    addSpawned(panel, tracker);
    panel.setAreas(frontPageAreas());
    tracker.clearForLoad();
    on.clear();
    test_panel::drawFrames(panel, 2);
    const auto at = test_panel::targetAt("row", actions::TURN_BACK_ON);
    REQUIRE(at);
    for (int i = 0; i < 3; ++i) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("front-page-after-load"));
}

TEST_CASE("Panel render: the front page, three recent runs, the ray on the spawn", "[.render]")
{
    test_panel::PanelContext context;
    test_texts::loadEnglish();
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    registry.add({ .id = "actors.spawn",
        .actionClass = actions::ActionClass::Persistent,
        .params = { { .name = "count", .type = actions::ParamType::Int, .defaultValue = actions::Value(1) } },
        .run =
            [](const actions::Params&) {
                return actions::ActionResult::done("Spawned 5 × Raider Waster, as foes. The front page lists them, with Remove.");
            },
        .describe =
            [](const actions::Params&) {
                return std::string("Raider Waster, as foes");
            } });
    addSpawned(panel, tracker);
    const auto addNamed = [&registry](const char* id, const char* name, const char* result) {
        registry.add({ .id = id,
            .actionClass = actions::ActionClass::Persistent,
            .params = { { .name = "count", .type = actions::ParamType::Int, .defaultValue = actions::Value(1) } },
            .run =
                [result](const actions::Params&) {
                    return actions::ActionResult::done(result);
                },
            .describe =
                [name](const actions::Params&) {
                    return std::string(name);
                } });
    };
    addNamed("items.add", "Stimpak", "Added 25 × Stimpak.");
    addNamed("navigation.goMarker", "Sanctuary Hills", "At Sanctuary Hills.");
    panel.setAreas(frontPageAreas());
    registry.run("navigation.goMarker", {});
    registry.run("items.add", { { "count", 25 } });
    registry.run("actors.spawn", { { "count", 5 } });
    test_panel::drawFrames(panel, 2);
    const auto at = test_panel::targetAt("row", "frontPage.recent.0");
    REQUIRE(at);
    for (int i = 0; i < 3; ++i) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("front-page-recent"));
}

TEST_CASE("Panel render: the front page's Saves, the newest checkpoint with Load, the ray on it", "[.render]")
{
    test_panel::PanelContext context;
    test_texts::loadEnglish();
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    const areas::developer::CheckpointsHost host{ .read =
                                                      [] {
                                                          return session::CheckpointsRead{ .checkpoints = {
                                                                                               { .name = "Lighting test",
                                                                                                   .playerId = "8B197FC5",
                                                                                                   .place = "Sanctuary Hills",
                                                                                                   .gameTime = "2287-10-22T08:00",
                                                                                                   .saved = "2026-12-05T20:10:00" },
                                                                                               { .name = "Combat test",
                                                                                                   .playerId = "8B197FC5",
                                                                                                   .place = "Corvega Assembly Plant",
                                                                                                   .gameTime = "2287-10-23T21:14",
                                                                                                   .saved = "2026-12-06T09:41:00" },
                                                                                           } };
                                                      },
        .playerId =
            [] {
                return std::string("8B197FC5");
            },
        .saves =
            [] {
                return std::vector<std::string>{ "Combat test (_8B197FC5)", "Lighting test (_8B197FC5)" };
            } };
    addSpawned(panel, tracker);
    panel.addFrontPageView(std::make_shared<areas::developer::SavesView>(host, nullptr));
    panel.setAreas(frontPageAreas());
    test_panel::drawFrames(panel, 2);
    const auto at = test_panel::targetAt("row", "checkpoint:Combat test (_8B197FC5)");
    REQUIRE(at);
    for (int i = 0; i < 3; ++i) {
        test_panel::drawFrame(panel, ImVec2(at->x - 200.0f, at->y));
    }
    WARN("Saved " << test_render::saveRender("front-page-saves"));
}

namespace
{
    /**
     * Navigation » Map markers as the design's preview has it: the Commonwealth's markers, some not discovered, and Far
     * Harbor's, the panel's other areas after it.
     */
    struct MarkersSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        navigation::MarkerList list;
        std::shared_ptr<areas::navigation::MapMarkersView> view;

        MarkersSetup()
        {
            test_texts::loadEnglish();
            std::vector<navigation::MarkerRecord> markers;
            std::uint32_t formId = 0x100;
            for (const auto& [name, shown] : std::initializer_list<std::pair<const char*, bool>>{ { "Abernathy Farm", true },
                     { "Back Street Apparel", false },
                     { "Boston Airport", false },
                     { "Bunker Hill", true },
                     { "Cambridge Police Station", true },
                     { "The Castle", false },
                     { "Concord", true },
                     { "Corvega Assembly Plant", true },
                     { "Diamond City", true } }) {
                markers.push_back(
                    { .formId = formId, .plugin = "Fallout4.esm", .localId = formId, .name = name, .worldspace = 0x3C, .shown = shown, .fastTravel = shown && formId != 0x400 });
                formId += 0x100;
            }
            markers.push_back({ .formId = 0x03000800, .plugin = "DLCCoast.esm", .localId = 0x800, .name = "Nakano Residence", .worldspace = 0x0300B0F });
            list = navigation::MarkerList({ { .formId = 0x3C, .plugin = "Fallout4.esm", .localId = 0x3C, .name = "Commonwealth" },
                                              { .formId = 0x0300B0F, .plugin = "DLCCoast.esm", .localId = 0xB0F, .pluginRank = 3, .name = "Far Harbor" } },
                std::move(markers));
            view = std::make_shared<areas::navigation::MapMarkersView>(areas::navigation::MapMarkersHost{ .markers = [this] {
                return &list;
            } });
            panel.setAreas({ { .id = "navigation", .pages = { { .id = "markers", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            test_panel::drawFrames(panel, 3);
        }
    };
}

TEST_CASE("Panel render: Navigation » Map markers, one worldspace, the ray on a marker not discovered", "[.render]")
{
    MarkersSetup setup;
    setup.view->setFrom(1);
    test_panel::drawFrames(setup.panel, 2);
    const auto at = test_panel::targetAt("row", "Fallout4.esm:0x300");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("navigation-markers"));
}

TEST_CASE("Panel render: Navigation » Map markers, All worldspaces, the ray on a marker's Visit", "[.render]")
{
    MarkersSetup setup;
    const auto at = test_panel::targetAt("button", "Fallout4.esm:0x400/Visit");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("navigation-markers-all"));
}

TEST_CASE("Panel render: Navigation » Test cells, Fallout4.esm folded, the ray on a cell", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto view = std::make_shared<areas::navigation::TestCellsView>(areas::navigation::TestCellsHost{ .loaded = [](const navigation::TestCell&) {
        return true;
    } });
    const auto markers = std::make_shared<areas::navigation::MapMarkersView>(areas::navigation::MapMarkersHost{ .markers = [] {
        return static_cast<const navigation::MarkerList*>(nullptr);
    } });
    panel.setAreas({ { .id = "navigation", .pages = { { .id = "markers", .view = markers }, { .id = "testCells", .view = view } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 1);
    test_panel::drawFrames(panel, 3);
    test_panel::pressTarget(panel, "row", "section:Fallout4.esm");
    const auto at = test_panel::targetAt("row", "TestTony");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("navigation-test-cells"));
}

TEST_CASE("Panel render: Navigation » Bookmarks, the ray on one whose plugin is not loaded", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto view = std::make_shared<areas::navigation::BookmarksView>(areas::navigation::BookmarksHost{
        .read =
            [] {
                return navigation::BookmarksRead{
                    .bookmarks = { { .name = "Lighting test", .plugin = "Fallout4.esm", .place = "Sanctuary Hills", .saved = "2026-11-30T21:15:00" },
                        { .name = "Nuka-Town market", .plugin = "DLCNukaWorld.esm", .place = "Nuka-Town USA", .heading = 90.0f, .saved = "2026-11-28T10:00:00" },
                        { .name = "Weapons range", .plugin = "Fallout4.esm", .place = "DebugRange", .saved = "2026-11-20T09:41:00" },
                        { .name = "Corvega roof", .plugin = "Fallout4.esm", .place = "Corvega Assembly Plant", .saved = "2026-11-02T14:05:00" } }
                };
            },
        .place =
            [](const navigation::Bookmark& bookmark) {
                return bookmark.plugin == "Fallout4.esm" ? navigation::BookmarkPlace::Available : navigation::BookmarkPlace::PluginMissing;
            } });
    panel.setAreas({ { .id = "navigation", .pages = { { .id = "bookmarks", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 0);
    test_panel::drawFrames(panel, 3);
    const auto at = test_panel::targetAt("row", "bookmark:Nuka-Town market");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("navigation-bookmarks"));
}

namespace
{
    /**
     * World » Weather as the design's preview has it: a weather of each kind and more, DLC03FarHarborFog showing, the
     * Time page before it.
     */
    struct WeatherSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        world::WeatherList list{ { { .plugin = "Fallout4.esm", .localId = 0x2B52A, .formId = 0x2B52A, .editorId = "CommonwealthClear", .kind = world::WeatherKind::Clear },
            { .plugin = "Fallout4.esm", .localId = 0x1D670E, .formId = 0x1D670E, .editorId = "CommonwealthSunny", .kind = world::WeatherKind::Clear },
            { .plugin = "Fallout4.esm", .localId = 0x1CA7E4, .formId = 0x1CA7E4, .editorId = "CommonwealthRain", .kind = world::WeatherKind::Rain },
            { .plugin = "Fallout4.esm", .localId = 0x1CD096, .formId = 0x1CD096, .editorId = "CommonwealthMistyRain", .kind = world::WeatherKind::Rain },
            { .plugin = "DLCCoast.esm", .localId = 0x1A3AC, .formId = 0x0301A3AC, .editorId = "DLC03FarHarborFog", .kind = world::WeatherKind::Fog },
            { .plugin = "Fallout4.esm", .localId = 0x1C3473, .formId = 0x1C3473, .editorId = "CommonwealthFoggy", .kind = world::WeatherKind::Fog },
            { .plugin = "Fallout4.esm", .localId = 0x1C3D5E, .formId = 0x1C3D5E, .editorId = "CommonwealthRadstorm", .kind = world::WeatherKind::Storm },
            { .plugin = "Fallout4.esm", .localId = 0x1C8556, .formId = 0x1C8556, .editorId = "CommonwealthOvercast", .kind = world::WeatherKind::Cloudy },
            { .plugin = "Fallout4.esm", .localId = 0x1F61A1, .formId = 0x1F61A1, .editorId = "CommonwealthDusty", .kind = world::WeatherKind::Clear } } };
        bool held = true;
        std::shared_ptr<areas::world::WeatherView> view;

        WeatherSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<areas::world::WeatherView>(areas::world::WeatherHost{ .list =
                                                                                              [this] {
                                                                                                  return &list;
                                                                                              },
                .now =
                    [] {
                        return std::optional(areas::world::WeatherNow{ .formId = 0x0301A3AC, .name = "DLC03FarHarborFog", .plugin = "DLCCoast.esm" });
                    },
                .held =
                    [this] {
                        return held;
                    },
                .run =
                    [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler& onResult) {
                        onResult(actions::ActionResult::done("Set."));
                    } });
            // Hold, on while `held` is, so the area list has its dot on Weather
            registry.add({ .id = "world.holdWeather",
                .actionClass = actions::ActionClass::Temporary,
                .params = { { .name = "on", .type = actions::ParamType::Bool } },
                .run =
                    [this](const actions::Params& params) {
                        held = params.getBool("on");
                        return actions::ActionResult::done("Done.");
                    },
                .isOn =
                    [this] {
                        return held;
                    },
                .turnOff =
                    [this] {
                        held = false;
                        return actions::ActionResult::done("Done.");
                    },
                .isOverride = true });
            panel.setAreas({ { .id = "world", .pages = { { .id = "time" }, { .id = "weather", .view = view, .viewActions = { "world.holdWeather" } } } },
                { .id = "developer", .pages = { { .id = "console" } } } });
            registry.run("world.holdWeather", { { "on", held } });
            panel.openPage(0, 1);
            test_panel::drawFrames(panel, 3);
        }
    };
}

TEST_CASE("Panel render: World » Weather, Hold on, the ray on a clear weather", "[.render]")
{
    WeatherSetup setup;
    const auto at = test_panel::targetAt("row", "Fallout4.esm:0x2B52A");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("world-weather"));
}

TEST_CASE("Panel render: World » Weather, the Weather section folded, the ray on its heading", "[.render]")
{
    WeatherSetup setup;
    test_panel::pressTarget(setup.panel, "row", "section:weather");
    const auto at = test_panel::targetAt("row", "section:weather");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("world-weather-folded"));
}

namespace
{
    /**
     * A perk record of Fallout4.esm, its form ID also its local one, of one rank or a rank of a chain.
     */
    player::PerkRecord perkRecord(const std::uint32_t formId, std::string name, std::optional<std::size_t> special, const int value = 0, std::optional<std::uint32_t> next = {},
        const int level = 0)
    {
        return { .formId = formId,
            .plugin = "Fallout4.esm",
            .localId = formId,
            .name = std::move(name),
            .playable = true,
            .level = level,
            .next = next,
            .special = special,
            .specialValue = value };
    }
}

TEST_CASE("Panel render: Player » Perks, Perception folded, the ray on Big Leagues", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const player::PerkChart chart{ { perkRecord(0x1D2A, "Iron Fist", 0, 1, 0x1D2B),
        perkRecord(0x1D2B, "Iron Fist", 0, 1, {}, 9),
        perkRecord(0x1D2C, "Big Leagues", 0, 2, 0x1D2D),
        perkRecord(0x1D2D, "Big Leagues", 0, 2, {}, 7),
        perkRecord(0x1D2E, "Armorer", 0, 3),
        perkRecord(0x1D30, "Pickpocket", 1, 1),
        perkRecord(0x1D31, "Rifleman", 1, 2),
        perkRecord(0x1D40, "Cap Collector", 3, 1),
        perkRecord(0x1D50, "Fortune Finder", 6, 1),
        perkRecord(0x1D51, "Scrounger", 6, 2),
        perkRecord(0x1D60, "Gift of Gab", {}) } };
    std::map<std::uint32_t, int> ranks{ { 0x1D2A, 2 }, { 0x1D50, 1 } };
    const auto view = std::make_shared<areas::player::PerksView>(areas::player::PerksHost{ .chart =
                                                                                               [&chart] {
                                                                                                   return &chart;
                                                                                               },
        .rank =
            [&ranks](const player::Perk& perk) {
                return std::optional(ranks[perk.localId]);
            },
        .run =
            [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler& onResult) {
                onResult(actions::ActionResult::done("Set."));
            },
        .rankText =
            [](std::uint32_t) {
                return std::string("Melee weapons do 20% more damage");
            } });
    panel.setAreas(
        { { .id = "player", .pages = { { .id = "cheats" }, { .id = "character" }, { .id = "perks", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 2);
    test_panel::drawFrames(panel, 3);
    test_panel::pressTarget(panel, "row", "section:perception");
    const auto at = test_panel::targetAt("row", "Fallout4.esm:0x1D2C");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("player-perks"));
}

TEST_CASE("Panel render: Actors » Spawn, All plugins by type, Humans folded, the ray on a feral ghoul", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    using cheats_tools::actors::NpcType;
    cheats_tools::actors::NpcIndex index{ { "Fallout4.esm", "DLCRobot.esm" },
        { { .formId = 0x0001E6D3, .plugin = 0, .localId = 0x1E6D3, .name = "Raider", .type = NpcType::Humans, .leveled = true },
            { .formId = 0x00002F1E, .plugin = 0, .localId = 0x2F1E, .name = "Piper Wright", .type = NpcType::Humans, .unique = true },
            { .formId = 0x0001F3F4, .plugin = 0, .localId = 0x1F3F4, .name = "Gunner", .type = NpcType::Humans, .leveled = true },
            { .formId = 0x0002C4C1, .plugin = 0, .localId = 0x2C4C1, .name = "Mirelurk", .type = NpcType::Creatures },
            { .formId = 0x0002C4C2, .plugin = 0, .localId = 0x2C4C2, .name = "Radscorpion", .type = NpcType::Creatures },
            { .formId = 0x0003A4D1, .plugin = 0, .localId = 0x3A4D1, .name = "Feral Ghoul", .type = NpcType::Ghouls, .leveled = true },
            { .formId = 0x01000800, .plugin = 1, .localId = 0x800, .name = "Assaultron", .type = NpcType::Robots } },
        { { .name = "Raiders", .npcs = { { .plugin = "Fallout4.esm", .localId = 0x1E6D3 } } } } };
    const auto view = std::make_shared<areas::actors::NpcSpawnView>(areas::actors::NpcSpawnHost{ .index = [&index]() -> const cheats_tools::actors::NpcIndex* {
                                                                                                    return &index;
                                                                                                },
        .run =
            [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler& onResult) {
                onResult(actions::ActionResult::done("Spawned."));
            } });
    panel.setAreas({ { .id = "actors", .pages = { { .id = "spawn", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 0);
    view->setSource(*index.sourceById("all"));
    test_panel::drawFrames(panel, 3);
    test_panel::pressTarget(panel, "row", "section:humans");
    const auto at = test_panel::targetAt("row", "Fallout4.esm:0x3A4D1");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("actors-spawn"));
}

namespace
{
    /**
     * Player » Cheats as the mod's Player module lays it out, over actions of the test's own: each cheat a switch that is
     * on where `on` has it, refused by its check where `blocked` has it, and each magnitude a value over its stops.
     */
    struct CheatsSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::map<std::string, bool> on;
        std::set<std::string> blocked;

        CheatsSetup()
        {
            test_texts::loadEnglish();
            actions::ActionRegistry moduleRegistry;
            actions::SessionTracker moduleTracker{ moduleRegistry };
            ui::ToolPanel modulePanel{ moduleRegistry, moduleTracker };
            const auto modules = areas::makeModules({ .registry = moduleRegistry, .tracker = moduleTracker, .panel = modulePanel });
            const auto shown = areas::panelAreas(modules);
            const auto player = std::ranges::find(shown, std::string("player"), &ui::Area::id);
            REQUIRE(player != shown.end());
            for (const auto& row : player->pages[0].rows) {
                if (row.under.empty()) {
                    addSwitch(row.actionId);
                } else {
                    addMagnitude(row.actionId);
                }
            }
            panel.setAreas({ { .id = "favorites", .pages = { { .id = "favorites" } }, .onePage = true },
                { .id = "items", .pages = { { .id = "browser" } } },
                { .id = "player", .pages = { player->pages[0], { .id = "character" }, { .id = "perks" } } },
                { .id = "navigation", .pages = { { .id = "markers" } } },
                { .id = "world", .pages = { { .id = "time" } } },
                { .id = "actors", .pages = { { .id = "spawn" } } },
                { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(2, 0);
            test_panel::drawFrames(panel, 3);
        }

        void addSwitch(const std::string& id)
        {
            registry.add({ .id = id,
                .actionClass = actions::ActionClass::Temporary,
                .params = { { .name = "on", .type = actions::ParamType::Bool } },
                .run =
                    [this, id](const actions::Params& params) {
                        on[id] = params.getBool("on");
                        return actions::ActionResult::done("Switched.");
                    },
                .check =
                    [this, id](const actions::Params&) {
                        return blocked.contains(id) ? common::text("player.hook.unavailable") : std::string();
                    },
                .isOn =
                    [this, id] {
                        return on[id];
                    },
                .turnOff =
                    [this, id] {
                        on[id] = false;
                        return actions::ActionResult::done("Off.");
                    } });
        }

        void addMagnitude(const std::string& id)
        {
            const bool chems = id == "player.chemDuration";
            const std::vector<float> stops =
                chems ? std::vector<float>{ 5.0f, 10.0f, 25.0f, 50.0f, 100.0f } : std::vector<float>{ 4.0f, 5.0f, 10.0f, 25.0f, 100.0f, 1000.0f, 9999.0f };
            const auto text = [chems](const float value) {
                return chems ? std::format("\u00d7{}", static_cast<int>(value)) : std::to_string(static_cast<int>(value));
            };
            const actions::ValueSpec spec{ .value = chems ? 25.0f : 10.0f,
                .min = stops.front(),
                .max = stops.back(),
                .detail = chems ? "(Default: \u00d75)" : "(Default: 10)",
                .stops = stops,
                .text = text };
            registry.add({ .id = id,
                .actionClass = actions::ActionClass::Persistent,
                .params = { { .name = "value", .type = actions::ParamType::Int } },
                .run =
                    [](const actions::Params&) {
                        return actions::ActionResult::done("Set.");
                    },
                .readValue =
                    [spec] {
                        return std::optional(spec);
                    } });
        }
    };
}

TEST_CASE("Panel render: Player » Cheats as it first opens, God mode and Infinite ammo on, Combat folded with Longer chems on, the ray on God mode", "[.render]")
{
    CheatsSetup setup;
    setup.on["player.godMode"] = true;
    setup.on["player.infiniteAmmo"] = true;
    setup.on["player.longerChems"] = true;
    test_panel::pointAt(setup.panel, "row", "player.godMode");
    WARN("Saved " << test_render::saveRender("player-cheats-first"));
}

TEST_CASE("Panel render: Player » Cheats, Combat open, Longer chems on with its duration in amber, the ray on it", "[.render]")
{
    CheatsSetup setup;
    setup.on["player.godMode"] = true;
    setup.on["player.longerChems"] = true;
    test_panel::pressTarget(setup.panel, "row", "section:common");
    test_panel::pressTarget(setup.panel, "row", "section:combat");
    test_panel::pointAt(setup.panel, "row", "player.chemDuration");
    WARN("Saved " << test_render::saveRender("player-cheats-combat"));
}

TEST_CASE("Panel render: Player » Cheats, Survival and exploration open, the hook not held, the ray on Easy lockpicking", "[.render]")
{
    CheatsSetup setup;
    setup.on["player.godMode"] = true;
    setup.on["player.longerChems"] = true;
    for (const auto id : { "player.oneShotKill",
             "player.alwaysCritical",
             "player.noSpread",
             "player.noSway",
             "player.longerChems",
             "player.perfectVats",
             "player.moreStoredCriticals",
             "player.perfectStealth",
             "player.easyLockpicking" }) {
        setup.blocked.insert(id);
    }
    test_panel::pressTarget(setup.panel, "row", "section:common");
    test_panel::pressTarget(setup.panel, "row", "section:survival");
    test_panel::pointAt(setup.panel, "row", "player.easyLockpicking");
    WARN("Saved " << test_render::saveRender("player-cheats-survival"));
}

TEST_CASE("Panel render: World » Difficulty, Hard, damage dealt 2.00x, the ray on it", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto times = [](const float value) {
        return std::format("{:.2f}×", value);
    };
    const std::vector<float> stops{ 0.1f, 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f, 5.0f, 10.0f };
    const auto add = [&](const char* id, actions::ValueSpec spec) {
        registry.add({ .id = id,
            .actionClass = actions::ActionClass::Persistent,
            .params = { { .name = "value", .type = actions::ParamType::Float } },
            .run =
                [](const actions::Params&) {
                    return actions::ActionResult::done("Set.");
                },
            .readValue =
                [spec] {
                    return std::optional(spec);
                } });
    };
    add("world.difficulty", { .value = 3.0f, .max = 4.0f, .detail = "(Default: Normal)", .choices = { "Very Easy", "Easy", "Normal", "Hard", "Very Hard" } });
    add("world.damageTaken", { .value = 1.0f, .max = 10.0f, .detail = "(Default: 1.00×) Hard's own: 1.50×.", .stops = stops, .text = times });
    add("world.damageDealt", { .value = 2.0f, .max = 10.0f, .detail = "(Default: 1.00×) Hard's own: 0.75×.", .stops = stops, .text = times });
    panel.setAreas({ { .id = "world",
                         .pages = { { .id = "time" },
                             { .id = "difficulty",
                                 .rows = { { .actionId = "world.difficulty",
                                               .note =
                                                   [] {
                                                       return std::string("Hard: you deal 0.75\u00d7 damage and take 1.50\u00d7.");
                                                   } },
                                     { .actionId = "world.damageDealt" },
                                     { .actionId = "world.damageTaken",
                                         .note =
                                             [] {
                                                 return std::string("With yours on top: you deal 1.50\u00d7 damage and take 1.50\u00d7.");
                                             } } } } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 1);
    test_panel::drawFrames(panel, 3);
    const auto at = test_panel::targetAt("row", "world.damageDealt");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("world-difficulty"));
}

TEST_CASE("Panel render: Player » Character's condition, Repair power armor out of power armor, the ray on it", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto addValue = [&](const char* id, actions::ValueSpec spec) {
        registry.add({ .id = id,
            .actionClass = actions::ActionClass::Persistent,
            .params = { { .name = "value", .type = actions::ParamType::Float } },
            .run =
                [](const actions::Params&) {
                    return actions::ActionResult::done("Set.");
                },
            .readValue =
                [spec] {
                    return std::optional(spec);
                } });
    };
    addValue("player.health", { .value = 185.0f, .min = 1.0f, .max = 245.0f, .detail = "185 of 245" });
    addValue("player.ap", { .value = 110.0f, .max = 130.0f, .detail = "110 of 130" });
    addValue("player.radiation", { .value = 62.0f, .max = 1000.0f });
    const auto addAction = [&](const char* id, std::string why) {
        registry.add({ .id = id,
            .actionClass = actions::ActionClass::Persistent,
            .run =
                [](const actions::Params&) {
                    return actions::ActionResult::done("Done.");
                },
            .check =
                [why](const actions::Params&) {
                    return why;
                } });
    };
    addAction("player.restore", "");
    addAction("player.cure", "");
    addAction("player.repairPowerArmor", common::text("player.repairPowerArmor.notWorn"));
    panel.setAreas({ { .id = "player",
                         .pages = { { .id = "cheats" },
                             { .id = "character",
                                 .rows = { { .actionId = "player.health", .section = "condition" },
                                     { .actionId = "player.ap", .section = "condition" },
                                     { .actionId = "player.radiation", .section = "condition" },
                                     { .actionId = "player.restore", .section = "condition" },
                                     { .actionId = "player.cure", .section = "condition" },
                                     { .actionId = "player.repairPowerArmor", .section = "condition" } } } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 1);
    test_panel::drawFrames(panel, 3);
    const auto at = test_panel::targetAt("row", "player.repairPowerArmor");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("player-character-repair"));
}

TEST_CASE("Panel render: World » Time, the game at 25% speed, the ray on it, then the front page listing it", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto addValue = [&](const char* id, actions::ValueSpec spec) {
        registry.add({ .id = id,
            .actionClass = actions::ActionClass::Persistent,
            .params = { { .name = "value", .type = actions::ParamType::Float } },
            .run =
                [](const actions::Params&) {
                    return actions::ActionResult::done("Set.");
                },
            .readValue =
                [spec] {
                    return std::optional(spec);
                } });
    };
    addValue("world.hour", { .value = 21.25f, .max = 23.75f, .step = 0.25f, .detail = "23 October 2287, 21:15.", .text = [](const float) {
                                return std::string("21:15");
                            } });
    addValue("world.day", { .value = 23.0f, .min = 1.0f, .max = 31.0f, .step = 1.0f });
    addValue("world.month",
        { .value = 10.0f,
            .min = 1.0f,
            .max = 12.0f,
            .choices = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" } });
    addValue("world.year", { .value = 2287.0f, .min = 2287.0f, .max = 2300.0f, .step = 1.0f });
    bool frozen = false;
    registry.add({ .id = "world.freezeTime",
        .actionClass = actions::ActionClass::Temporary,
        .params = { { .name = "on", .type = actions::ParamType::Bool } },
        .run =
            [&frozen](const actions::Params& params) {
                frozen = params.getBool("on");
                return actions::ActionResult::done("Done.");
            },
        .isOn =
            [&frozen] {
                return frozen;
            },
        .turnOff =
            [&frozen] {
                frozen = false;
                return actions::ActionResult::done("Done.");
            },
        .isOverride = true });
    addValue("world.timescale",
        { .value = 60.0f,
            .min = 1.0f,
            .max = 500.0f,
            .detail = "(Default: 20)",
            .stops = { 1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 30.0f, 60.0f, 120.0f, 200.0f, 300.0f, 400.0f, 500.0f } });
    float speed = 1.0f;
    const auto percent = [](const float value) {
        return std::format("{}%", std::lround(value * 100.0f));
    };
    registry.add({ .id = "world.gameSpeed",
        .actionClass = actions::ActionClass::Temporary,
        .params = { { .name = "value", .type = actions::ParamType::Float } },
        .run =
            [&speed](const actions::Params& params) {
                speed = params.getFloat("value");
                return actions::ActionResult::done("Set.");
            },
        .favorite = false,
        .recent = false,
        .isOn =
            [&speed] {
                return !common::fEqual(speed, 1.0f);
            },
        .turnOff =
            [&speed] {
                speed = 1.0f;
                return actions::ActionResult::done("Done.");
            },
        .onName =
            [&speed, percent] {
                return common::formatText("world.gameSpeed.name", percent(speed));
            },
        .readValue =
            [&speed, percent] {
                return std::optional(actions::ValueSpec{ .value = speed,
                    .max = 2.0f,
                    .detail = "(Default: 100%)",
                    .stops = { 0.0f, 0.01f, 0.05f, 0.1f, 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f },
                    .text = percent });
            } });
    panel.setAreas({ { .id = "world",
                         .pages = { { .id = "time",
                                        .rows = { { .actionId = "world.hour", .section = "date" },
                                            { .actionId = "world.day", .section = "date" },
                                            { .actionId = "world.month", .section = "date" },
                                            { .actionId = "world.year", .section = "date" },
                                            { .actionId = "world.freezeTime", .section = "flow" },
                                            { .actionId = "world.timescale", .section = "flow" },
                                            { .actionId = "world.gameSpeed", .section = "flow" } } },
                             { .id = "difficulty" } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    registry.run("world.gameSpeed", { { "value", 0.25f } });
    panel.openPage(0, 0);
    test_panel::drawFrames(panel, 3);
    const auto at = test_panel::targetAt("row", "world.gameSpeed");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("world-time-game-speed"));

    panel.openFrontPage();
    test_panel::drawFrames(panel, 3);
    const auto onNow = test_panel::targetAt("row", "world.gameSpeed");
    REQUIRE(onNow);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *onNow);
    }
    WARN("Saved " << test_render::saveRender("front-page-game-speed"));
}

TEST_CASE("Panel render: World » Survival in a Survival save, fast travel on, the ray on Allow Survival again", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto days = [](const float value) {
        return std::format("{} days", static_cast<int>(value));
    };
    const std::vector<float> stops{ 1, 2, 3, 5, 7, 10, 14, 20, 35, 60, 80 };
    const auto add = [&](const std::string& id, actions::ValueSpec spec) {
        registry.add({ .id = id,
            .actionClass = actions::ActionClass::Persistent,
            .params = { { .name = "value", .type = actions::ParamType::Int } },
            .run =
                [](const actions::Params&) {
                    return actions::ActionResult::done("Set.");
                },
            .readValue =
                [spec] {
                    return std::optional(spec);
                } });
    };
    add("survival.fastTravel", { .value = 1.0f, .max = 1.0f, .detail = "(Default: Off)", .toggle = true });
    add("survival.stimpaksHealLimbs", { .value = 0.0f, .max = 1.0f, .detail = "(Default: Off)", .toggle = true });
    add("survival.companionsHeal", { .value = 0.0f, .max = 1.0f, .detail = "(Default: Off)", .toggle = true });
    add("survival.encumbranceEffects", { .value = 1.0f, .max = 1.0f, .detail = "(Default: On)", .toggle = true });
    add("survival.cellRespawnDays", { .value = 35.0f, .min = 1.0f, .max = 80.0f, .detail = "(Default: 35 days)", .stops = stops, .text = days });
    add("survival.clearedCellRespawnDays", { .value = 80.0f, .min = 1.0f, .max = 80.0f, .detail = "(Default: 80 days)", .stops = stops, .text = days });
    registry.add({ .id = "survival.allowAgain",
        .actionClass = actions::ActionClass::Destructive,
        .run =
            [](const actions::Params&) {
                return actions::ActionResult::done("Allowed.");
            },
        .check =
            [](const actions::Params&) {
                return std::string("Not available: this save is in Survival already.");
            } });
    panel.setAreas({ { .id = "world",
                         .pages = { { .id = "time" },
                             { .id = "difficulty" },
                             { .id = "survival",
                                 .rows = { { .actionId = "survival.fastTravel", .section = "rules" },
                                     { .actionId = "survival.stimpaksHealLimbs", .section = "rules" },
                                     { .actionId = "survival.companionsHeal", .section = "rules" },
                                     { .actionId = "survival.encumbranceEffects", .section = "rules" },
                                     { .actionId = "survival.cellRespawnDays", .section = "respawn" },
                                     { .actionId = "survival.clearedCellRespawnDays", .section = "respawn" },
                                     { .actionId = "survival.allowAgain", .section = "mode" } } },
                             { .id = "quests" } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 2);
    test_panel::drawFrames(panel, 3);
    const auto at = test_panel::targetAt("row", "survival.allowAgain");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("world-survival"));
}

TEST_CASE("Panel render: World » Toggles, combat AI stopped and the ray on it, then Clear the area and its question", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    std::vector<ui::PageRow> rows;
    const auto add = [&](const std::string& id, const std::string& section) {
        registry.add({ .id = id,
            .actionClass = actions::ActionClass::Temporary,
            .params = { { .name = "on", .type = actions::ParamType::Bool } },
            .run =
                [](const actions::Params&) {
                    return actions::ActionResult::done("On.");
                },
            .isOn =
                [id] {
                    return id == "world.noCombatAI";
                },
            .turnOff =
                [] {
                    return actions::ActionResult::done("Off.");
                } });
        rows.push_back({ .actionId = id, .section = section });
    };
    for (const auto* id : { "world.noAI", "world.noCombatAI", "world.noDetection", "world.noMovement", "world.noAnimations", "world.noSchedules" }) {
        add(id, "actors");
    }
    add("world.noGrass", "landscape");
    for (const auto* id : { "clearArea.kill", "clearArea.pacify", "clearArea.resurrect" }) {
        registry.add({ .id = id,
            .actionClass = actions::ActionClass::Destructive,
            .run =
                [](const actions::Params&) {
                    return actions::ActionResult::done("Done.");
                },
            .favorite = false,
            .confirmTexts =
                [](const actions::Params&) {
                    return actions::ConfirmTexts{ .title = "Kill 7 actors?",
                        .text = "Within 50 meters: Raider × 4, Attack Dog × 2, Raider Psycho. Left out: Piper. The game saves their deaths." };
                } });
        rows.push_back({ .actionId = id, .section = "area" });
    }
    panel.setAreas(
        { { .id = "world",
              .pages = { { .id = "time" }, { .id = "difficulty" }, { .id = "survival" }, { .id = "workshops" }, { .id = "quests" }, { .id = "toggles", .rows = rows } } },
            { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 5);
    test_panel::drawFrames(panel, 3);
    const auto at = test_panel::targetAt("row", "world.noCombatAI");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("world-toggles"));

    panel.runRow("clearArea.kill", {}, {});
    test_panel::drawFrames(panel, 30);
    WARN("Saved " << test_render::saveRender("world-toggles-question"));
}

TEST_CASE("Panel render: World » Workshops in Sanctuary Hills, Settlers and Actions open, the ray on a settler", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    std::vector<ui::PageRow> rows;
    const auto add = [&](const std::string& id, const std::string& section, std::vector<int> stops, const bool count) {
        registry.add({ .id = id,
            .actionClass = actions::ActionClass::Persistent,
            .params = count ? std::vector<actions::ParamDef>{ { .name = "count", .type = actions::ParamType::Int, .defaultValue = 1 } } : std::vector<actions::ParamDef>{},
            .run = [](const actions::Params&) {
                return actions::ActionResult::done("Done.");
            } });
        rows.push_back({ .actionId = id, .section = section, .stops = std::move(stops) });
    };
    for (const auto* id : { "random", "male", "female", "guard", "brahmin" }) {
        add(std::string("workshop.settler.") + id, "settlers", { 1, 2, 3, 5, 10 }, true);
    }
    for (const auto* id : { "weapons", "armor", "caravan" }) {
        add(std::string("workshop.bench.") + id, "benches", {}, false);
    }
    for (const auto* id : { "workshop.halveBuildSize", "workshop.doubleBuildSize", "workshop.happiness", "workshop.repair" }) {
        add(id, "actions", {}, false);
    }
    add("workshop.components", "actions", { 100, 250, 500, 1000 }, true);
    add("workshop.unlocks", "actions", {}, false);
    const auto view = std::make_shared<areas::world::WorkshopsView>([]() -> std::optional<std::string> {
        return std::string("Sanctuary Hills");
    });
    panel.setAreas({ { .id = "world",
                         .pages = { { .id = "time" },
                             { .id = "survival" },
                             { .id = "workshops", .rows = rows, .view = view, .foldingSections = true, .openAtFirst = { "settlers", "actions" } },
                             { .id = "quests" } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 2);
    test_panel::drawFrames(panel, 3);
    const auto at = test_panel::targetAt("row", "workshop.settler.male");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("world-workshops"));
}

TEST_CASE("Panel render: World » Quests, Fallout4.esm, Running open, the ray on a quest", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    std::vector<cheats_tools::world::QuestEntry> entries;
    std::map<std::uint32_t, cheats_tools::world::QuestState> states;
    const auto add = [&](const std::uint32_t localId, const char* editorId, const char* name, const int type, const cheats_tools::world::QuestState state) {
        entries.push_back({ .formId = localId, .plugin = 0, .localId = localId, .editorId = editorId, .name = name, .type = type });
        states[localId] = state;
    };
    add(0xB1752, "MQ206", "The Molecular Level", 1, { .running = true, .shown = true, .stage = 30 });
    add(0x20000, "MS04", "Here There Be Monsters", 7, { .running = true });
    add(0x22A07, "MS16", "The Big Dig", 7, { .running = true, .shown = true });
    add(0x1A001D, "Min01", "Taking Independence", 4, { .running = true, .shown = true });
    add(0xA1412, "MinRadiantOwned01", "Defend <Alias=ActualLocation>", 4, { .running = true, .shown = true, .name = "Defend Sanctuary Hills" });
    add(0x99848, "MinRecruit02", "Kidnapping at <Alias=ActualLocation>", 4, { .running = true, .shown = true });
    add(0x1CC2A, "MQ102", "Out of Time", 1, { .running = true, .completed = true });
    add(0x1A001C, "Min00", "When Freedom Calls", 4, { .completed = true });
    add(0x30000, "MS07a", "Long Time Coming", 7, {});
    add(0x40000, "MS09", "Last Voyage of the U.S.S. Constitution", 7, {});
    cheats_tools::world::QuestIndex index({ "Fallout4.esm", "DLCCoast.esm" }, std::move(entries));
    const auto view = std::make_shared<areas::world::QuestsView>(areas::world::QuestsHost{ .index = [&index]() -> const cheats_tools::world::QuestIndex* {
                                                                                              return &index;
                                                                                          },
        .state = [&states](const std::uint32_t formId) -> std::optional<cheats_tools::world::QuestState> {
            return states[formId];
        },
        .open =
            [](std::uint32_t) {
            } });
    panel.setAreas({ { .id = "world", .pages = { { .id = "time" }, { .id = "weather" }, { .id = "difficulty" }, { .id = "quests", .view = view } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 3);
    view->setSource(*index.sourceById("Fallout4.esm"));
    test_panel::drawFrames(panel, 3);
    const auto at = test_panel::targetAt("row", "Fallout4.esm:0xA1412");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("world-quests"));
}

TEST_CASE("Panel render: a page under a page, a stand-in under World » Quests opened from a search", "[.render]")
{
    // a stand-in page under a page: a heading and a few lines
    struct StandIn : ui::PageView
    {
        std::optional<ui::PointedRow> draw(const float width, float) override
        {
            controls::sectionHeading("The quest", ImGui::GetCursorScreenPos().x + width);
            for (const auto* line : { "Status: Running, stage 30", "Type: Main", "Plugin: Fallout4.esm" }) {
                ui::drawMutedText(line, width);
            }
            return std::nullopt;
        }
    };

    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();

    struct ListStandIn : ui::PageView
    {
        std::optional<ui::PointedRow> draw(float, float) override
        {
            return std::nullopt;
        }

        std::size_t search(const search::SearchQuery& query) override
        {
            return query.empty() ? 0 : 1;
        }
    };

    // the front page, drawn first, has the Actors area's section, as in the game
    addSpawned(panel, tracker);
    panel.setAreas({ { .id = "world", .pages = { { .id = "time" }, { .id = "weather" }, { .id = "difficulty" }, { .id = "quests", .view = std::make_shared<ListStandIn>() } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.setSearchQuery("molecular");
    test_panel::drawFrames(panel, 2);
    panel.openPage(0, 3);
    panel.openChild(std::make_shared<StandIn>(), "The Molecular Level");
    test_panel::drawFrames(panel, 3);
    WARN("Saved " << test_render::saveRender("page-under-a-page"));
}

namespace
{
    /**
     * A quest's page as the design's preview has it: The Molecular Level, running at stage 30, three objectives (one not shown yet), five aliases, five
     * stages, four of them with a log entry and listed by Logged stages only, a target in the Mass Fusion building; under
     * World » Quests.
     */
    struct QuestPageSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::shared_ptr<areas::world::QuestPageView> view;

        QuestPageSetup()
        {
            test_texts::loadEnglish();
            using cheats_tools::world::ObjectiveState;
            view = std::make_shared<areas::world::QuestPageView>(areas::world::QuestPageHost{
                .progress =
                    [](std::uint32_t) {
                        return std::optional(cheats_tools::world::QuestProgress{ .state = { .running = true, .shown = true, .stage = 30 },
                            .stages = { { .index = 10, .done = true }, { .index = 20, .done = true }, { .index = 30, .done = true }, { .index = 40 }, { .index = 100 } },
                            .objectives = { { .index = 10, .state = ObjectiveState::Shown, .text = "Find the signal interceptor plans" },
                                { .index = 20, .state = ObjectiveState::Completed, .text = "Talk to Sturges" },
                                { .index = 30, .state = ObjectiveState::Hidden, .text = "Build the signal interceptor" } },
                            .aliases = { { .id = 1, .name = "Sturges", .holds = { { .name = "Sturges", .formId = 0x0001A4D8, .plugin = "Fallout4.esm" } } },
                                { .id = 2, .name = "Interceptor", .holds = { { .name = "Signal Interceptor", .formId = 0x0002ABD0, .plugin = "Fallout4.esm" } } },
                                { .id = 3,
                                    .name = "Settlers",
                                    .kind = cheats_tools::world::AliasKind::Collection,
                                    .holds = { { .name = "Marcy Long", .formId = 0x0001A4DA, .plugin = "Fallout4.esm" },
                                        { .name = "Jun Long", .formId = 0x0001A4DB, .plugin = "Fallout4.esm" },
                                        { .name = "Mama Murphy", .formId = 0x0001A4D9, .plugin = "Fallout4.esm" } } },
                                { .id = 4,
                                    .name = "MassFusion",
                                    .kind = cheats_tools::world::AliasKind::Location,
                                    .holds = { { .name = "Mass Fusion building", .formId = 0x0002ABD1, .plugin = "Fallout4.esm" } } },
                                { .id = 5, .name = "Courser" } } });
                    },
                .logs =
                    [](std::uint32_t) {
                        return std::vector<cheats_tools::world::StageLog>{ { .index = 10, .text = "Learned of the teleporter" },
                            { .index = 20, .text = "Brought the chip to an ally" },
                            { .index = 30, .text = "Gathering the parts" },
                            { .index = 100, .text = "Built the interceptor" } };
                    },
                .scripts =
                    [](std::uint32_t) {
                        using Value = f4cf::game::ScriptValue;
                        using Kind = Value::Kind;
                        const auto object = [](std::string type, std::string name, const std::uint32_t formId) {
                            return Value{ .kind = Kind::Object,
                                .text = std::move(type),
                                .owner = { .formId = formId },
                                .ownerName = std::move(name),
                                .ownerPlugin = "Fallout4.esm" };
                        };
                        auto builder = object("ReferenceAlias", "Sturges", 0x0002ABCD);
                        builder.owner.aliasId = 1;
                        const Value part{ .kind = Kind::Struct,
                            .text = "mq00samplescript#part",
                            .members = { { "item", object("MiscObject", "Biometric Scanner", 0x0006907C) }, { "needed", { .kind = Kind::Whole, .whole = 1 } } },
                            .size = 2 };
                        return std::vector<f4cf::game::AttachedScript>{ { .name = "Fragments:Quests:QF_MQ00Sample" },
                            { .name = "MQ00SampleScript",
                                .state = "Waiting",
                                .variables = { { .name = "PartsFound", .value = { .kind = Kind::Whole, .whole = 2 } },
                                    { .name = "PlansRead", .value = { .kind = Kind::Switch, .on = true } },
                                    { .name = "LastPart", .value = part },
                                    { .name = "Courser" },
                                    { .name = "Alias_Sturges", .property = true, .value = builder },
                                    { .name = "MQ00InterceptorWorkshop", .property = true, .value = object("ObjectReference", "Workshop", 0x000250FE) },
                                    { .name = "Parts", .property = true, .value = { .kind = Kind::Array, .size = 4, .elements = { part, part, part } } },
                                    { .name = "TimeoutDays", .property = true, .value = { .kind = Kind::Decimal, .decimal = 2.5f } } } } };
                    },
                .origin =
                    [](std::uint32_t) {
                        using Value = f4cf::game::ConditionValue;
                        using Kind = Value::Kind;
                        const f4cf::game::ConditionLine keyword{ .function = "GetEventData",
                            .parameters = { { .kind = Kind::Text, .text = "GetIsID" }, { .kind = Kind::Text, .text = "K1" }, { .kind = Kind::Form, .text = "MQ00SampleStart" } },
                            .comparison = "==",
                            .value = { .whole = 1 } };
                        const f4cf::game::ConditionLine level{ .function = "GetLevel", .comparison = ">=", .value = { .whole = 10 }, .orNext = true };
                        const f4cf::game::ConditionLine dead{ .function = "GetDead",
                            .comparison = "==",
                            .value = { .whole = 0 },
                            .subject = f4cf::game::ConditionSubject::EventData };
                        return areas::world::QuestOrigin{ .event = "Script Event",
                            .starts = { { .event = "Script Event",
                                .nodes = { { .formId = 0x00249E50, .editorId = "MQ00SampleNode", .quests = 14, .random = true, .conditions = { keyword, level, dead } },
                                    { .formId = 0x00098138, .editorId = "MQScriptEvents", .conditions = { dead } } } } } };
                    },
                .target =
                    [](std::uint32_t) {
                        return std::optional<std::string>("Mass Fusion building");
                    },
                .run =
                    [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler&) {
                    },
                .loggedOnly =
                    [] {
                        return true;
                    },
                .setLoggedOnly =
                    [](bool) {
                    } });
            view->setQuest({ .formId = 0x0002ABCD, .name = "The Molecular Level", .editorId = "MQ00Sample", .plugin = "Fallout4.esm", .localId = 0x2ABCD, .type = 1 });
            panel.setAreas({ { .id = "world", .pages = { { .id = "time" }, { .id = "weather" }, { .id = "difficulty" }, { .id = "quests" } } },
                { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 3);
            panel.openChild(view, "The Molecular Level");
            test_panel::drawFrames(panel, 3);
        }
    };
}

TEST_CASE("Panel render: a quest's page, the ray on Quest target", "[.render]")
{
    QuestPageSetup setup;
    const auto at = test_panel::targetAt("row", "quest:target");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("world-quest"));
}

TEST_CASE("Panel render: a quest's page further down, the ray on stage 30", "[.render]")
{
    QuestPageSetup setup;
    for (auto* window : GImGui->Windows) {
        if (std::string_view(window->Name).find("Content") != std::string_view::npos) {
            ImGui::SetScrollY(window, window->ScrollMax.y);
        }
    }
    test_panel::drawFrames(setup.panel, 2);
    const auto at = test_panel::targetAt("row", "stage:30");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("world-quest-stages"));
}

TEST_CASE("Panel render: a quest's page, its aliases open, the ray on the collection", "[.render]")
{
    QuestPageSetup setup;
    const auto scrollTo = [&setup](const float share) {
        for (auto* window : GImGui->Windows) {
            if (std::string_view(window->Name).find("Content") != std::string_view::npos) {
                ImGui::SetScrollY(window, window->ScrollMax.y * share);
            }
        }
        test_panel::drawFrames(setup.panel, 2);
    };
    scrollTo(1.0f);
    const auto heading = test_panel::targetAt("row", "section:aliases");
    REQUIRE(heading);
    for (const bool pressed : { false, false, true, false, false }) {
        test_panel::drawFrame(setup.panel, *heading, pressed);
    }
    scrollTo(0.5f);
    const auto at = test_panel::targetAt("row", "alias:3");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("world-quest-aliases"));
}

TEST_CASE("Panel render: a quest's page, a script and Started by open, the ray on a property", "[.render]")
{
    QuestPageSetup setup;
    const auto scrollTo = [&setup](const float share) {
        for (auto* window : GImGui->Windows) {
            if (std::string_view(window->Name).find("Content") != std::string_view::npos) {
                ImGui::SetScrollY(window, window->ScrollMax.y * share);
            }
        }
        test_panel::drawFrames(setup.panel, 2);
    };
    // a target anywhere on the page, scrolled to
    const auto find = [&scrollTo](const char* key) {
        std::optional<ImVec2> at;
        for (int step = 0; step <= 10 && !at; ++step) {
            scrollTo(static_cast<float>(step) * 0.1f);
            at = test_panel::targetAt("row", key);
        }
        return at;
    };
    for (const auto* key : { "section:stages", "section:origin", "section:script:1", "section:objectives" }) {
        const auto heading = find(key);
        REQUIRE(heading);
        for (const bool pressed : { false, false, true, false, false }) {
            test_panel::drawFrame(setup.panel, *heading, pressed);
        }
    }
    scrollTo(0.8f);
    const auto at = test_panel::targetAt("row", "script:1:7");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(setup.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("world-quest-scripts"));
}

TEST_CASE("Panel render: Favorites, God mode on, World folded, the ray on Gauss Rifle pressed off", "[.render]")
{
    test_panel::PanelContext context;
    test_texts::loadEnglish();
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    const auto folder = std::filesystem::temp_directory_path() / "CheatsToolsFO4VR-tests" / "favorites-render";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    const auto file = folder / favorites::FAVORITES_FILE;
    areas::favorites::registerFavoriteActions(registry, file, favorites::ReadOn::Caller);
    registry.setFormCheck([](const actions::FormRef& ref) {
        return ref.plugin == "DLCCoast.esm" ? common::formatText("favorites.pluginMissing", ref.plugin) : std::string();
    });
    const auto done = [](const actions::Params&) {
        return actions::ActionResult::done("Done.");
    };
    bool godMode = true;
    registry.add({ .id = "player.godMode",
        .actionClass = actions::ActionClass::Temporary,
        .params = { { .name = "on", .type = actions::ParamType::Bool } },
        .run = done,
        .isOn =
            [&godMode] {
                return godMode;
            },
        .turnOff =
            [] {
                return actions::ActionResult::done("Off.");
            } });
    const auto form = [](const char* plugin, const std::uint32_t id) {
        return actions::Value(actions::FormRef{ .plugin = plugin, .localId = id });
    };
    registry.add({ .id = "items.add",
        .actionClass = actions::ActionClass::Persistent,
        .params = { { .name = "item", .type = actions::ParamType::Form }, { .name = "count", .type = actions::ParamType::Int, .defaultValue = actions::Value(1) } },
        .run = done });
    registry.add({ .id = "actors.spawn",
        .actionClass = actions::ActionClass::Persistent,
        .params = { { .name = "npc", .type = actions::ParamType::Form },
            { .name = "count", .type = actions::ParamType::Int, .defaultValue = actions::Value(1) },
            { .name = "as", .type = actions::ParamType::String, .defaultValue = actions::Value(std::string("default")) } },
        .run = done });
    registry.add({ .id = "world.setWeather",
        .actionClass = actions::ActionClass::Persistent,
        .params = { { .name = "weather", .type = actions::ParamType::Form }, { .name = "blend", .type = actions::ParamType::Bool, .defaultValue = actions::Value(false) } },
        .run = done });
    registry.add(
        { .id = "navigation.goMarker", .actionClass = actions::ActionClass::Persistent, .params = { { .name = "marker", .type = actions::ParamType::Form } }, .run = done });
    registry.add(
        { .id = "navigation.goBookmark", .actionClass = actions::ActionClass::Persistent, .params = { { .name = "name", .type = actions::ParamType::String } }, .run = done });
    REQUIRE(favorites::writeFavorites(file,
        { { .action = "player.godMode", .name = "God mode", .kept = "2026-11-20T10:00:00" },
            { .action = "items.add", .params = { { "item", form("Fallout4.esm", 0x023736) }, { "count", 25 } }, .name = "Stimpak", .kept = "2026-11-21T10:00:00" },
            { .action = "items.add",
                .params = { { "item", form("Fallout4.esm", 0x0D1EB0) }, { "count", 1 } },
                .name = "Gauss Rifle, with its ammo",
                .kept = "2026-11-22T10:00:00" },
            { .action = "items.add", .params = { { "item", form("DLCCoast.esm", 0x01A2B3) }, { "count", 1 } }, .name = "Harpoon Gun", .kept = "2026-11-23T10:00:00" },
            { .action = "actors.spawn",
                .params = { { "npc", form("Fallout4.esm", 0x01B5A4) }, { "count", 5 }, { "as", std::string("foe") } },
                .name = "Raider Waster, as foes",
                .kept = "2026-11-24T10:00:00" },
            { .action = "world.setWeather",
                .params = { { "weather", form("Fallout4.esm", 0x1C3D5E) }, { "blend", false } },
                .name = "CommonwealthRadstorm",
                .kept = "2026-11-25T10:00:00" },
            { .action = "navigation.goMarker", .params = { { "marker", form("Fallout4.esm", 0x0D0B5C) } }, .name = "Corvega Assembly Plant", .kept = "2026-11-26T10:00:00" },
            { .action = "navigation.goBookmark", .params = { { "name", std::string("Lighting test") } }, .name = "Lighting test", .kept = "2026-11-27T10:00:00" } })
            .empty());
    ui::FavoriteStars stars{ registry, [] {
                                return areas::favorites::favoritesStore();
                            } };
    ui::setFavoriteStars(&stars);
    const auto view = std::make_shared<areas::favorites::FavoritesView>(registry,
        areas::favorites::FavoritesHost{ .store =
                                             [] {
                                                 return areas::favorites::favoritesStore();
                                             },
            .run =
                [&panel](const std::string& id, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    panel.runRow(id, params, std::move(onResult));
                } });
    panel.setAreas({ { .id = "favorites", .pages = { { .id = "favorites", .view = view } }, .onePage = true },
        { .id = "items", .pages = { { .id = "browser" }, { .id = "bulk" } } },
        { .id = "player", .pages = { { .id = "cheats", .rows = { { .actionId = "player.godMode" } } }, { .id = "character" } } },
        { .id = "navigation", .pages = { { .id = "markers" }, { .id = "bookmarks" } } },
        { .id = "world", .pages = { { .id = "time" }, { .id = "weather" } } },
        { .id = "actors", .pages = { { .id = "spawn" } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    registry.run("player.godMode", { { "on", true } });
    panel.openPage(0, 0);
    test_panel::drawFrames(panel, 2);
    test_panel::pressTarget(panel, "row", "section:world");
    test_panel::pressTarget(panel, ui::STAR_TARGET, areas::favorites::FavoritesView::rowKey(2));
    const auto at = test_panel::targetAt("row", areas::favorites::FavoritesView::rowKey(2));
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, ImVec2(at->x - 200.0f, at->y));
    }
    WARN("Saved " << test_render::saveRender("favorites"));
    ui::setFavoriteStars(nullptr);
}

TEST_CASE("Panel render: Items » Mods, the held combat rifle, the ray on Automatic Receiver", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    using cheats_tools::items::ItemType;
    constexpr std::uint32_t receiver = 0x100;
    constexpr std::uint32_t barrel = 0x101;
    constexpr std::uint32_t muzzle = 0x102;
    constexpr std::uint32_t legendary = 0x103;
    constexpr std::uint32_t lining = 0x104;
    constexpr std::uint32_t rifle = 0x200;
    const std::vector rifleOnly{ rifle };
    cheats_tools::items::ModIndex index{ { { .name = "Fallout4.esm", .index = 0 } },
        { { .formId = receiver, .editorId = "ap_gun_Receiver", .name = "Receiver" },
            { .formId = barrel, .editorId = "ap_gun_Barrel" },
            { .formId = muzzle, .editorId = "ap_gun_Muzzle", .name = "Muzzle" },
            { .formId = legendary, .editorId = "ap_Legendary" },
            { .formId = lining, .editorId = "ap_armor_Lining" },
            { .formId = rifle, .editorId = "ma_CombatRifle" } },
        { { .formId = 0x1001, .name = "Standard Receiver", .attachPoint = receiver, .targetKeywords = rifleOnly },
            { .formId = 0x1002, .name = "Automatic Receiver", .attachPoint = receiver, .targetKeywords = rifleOnly, .looseItem = 0x5002 },
            { .formId = 0x1003, .name = "Hardened Receiver", .attachPoint = receiver, .targetKeywords = rifleOnly, .looseItem = 0x5003 },
            { .formId = 0x1004, .name = "Short Barrel", .attachPoint = barrel, .targetKeywords = rifleOnly },
            { .formId = 0x1005, .name = "Long Barrel", .attachPoint = barrel, .attachParents = { muzzle }, .targetKeywords = rifleOnly, .looseItem = 0x5005 },
            { .formId = 0x1006, .name = "Suppressor", .attachPoint = muzzle, .targetKeywords = rifleOnly, .looseItem = 0x5006 },
            { .formId = 0x1007, .name = "No Muzzle", .attachPoint = muzzle, .targetKeywords = rifleOnly },
            { .formId = 0x1008, .name = "Instigating", .attachPoint = legendary },
            { .formId = 0x1009, .name = "Two Shot", .attachPoint = legendary } } };
    const std::vector<areas::items::ModStack> stacks{
        { .formId = 0xDF42E,
            .plugin = "Fallout4.esm",
            .localId = 0xDF42E,
            .name = "Hardened Combat Rifle",
            .baseName = "Combat Rifle",
            .equipped = true,
            .target = { .kind = ItemType::Weapon, .slots = { receiver, barrel, legendary }, .keywords = rifleOnly, .attached = { 0x1003, 0x1005, 0x1007, 0x1008 } },
            .legendary = 0x1008 },
        { .formId = 0x7B9C7,
            .plugin = "Fallout4.esm",
            .localId = 0x7B9C7,
            .name = "Leather Left Arm",
            .equipped = true,
            .target = { .kind = ItemType::Armor, .slots = { lining } } },
        { .formId = 0x4822, .plugin = "Fallout4.esm", .localId = 0x4822, .name = "10mm Pistol", .target = { .kind = ItemType::Weapon, .slots = { legendary } } },
    };
    const auto view = std::make_shared<areas::items::ModsView>(areas::items::ModsHost{ .index = [&index]() -> const cheats_tools::items::ModIndex* {
                                                                                          return &index;
                                                                                      },
        .stacks =
            [&stacks] {
                return stacks;
            },
        .formRef =
            [](const std::uint32_t formId) {
                return std::optional(actions::FormRef{ .plugin = "Fallout4.esm", .localId = formId });
            },
        .itemName =
            [](const std::string& name) {
                return name;
            },
        .run =
            [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler& onResult) {
                onResult(actions::ActionResult::done("Attached Long Barrel."));
            } });
    panel.setAreas(
        { { .id = "items", .pages = { { .id = "browser" }, { .id = "mods", .view = view }, { .id = "bulk" } } }, { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 1);
    test_panel::drawFrames(panel, 3);
    const auto at = test_panel::targetAt("row", "Fallout4.esm:0x1002");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("items-mods"));
}

TEST_CASE("Panel render: Items » Stats, the held rifle with two stats changed, and a worn armor", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    using cheats_tools::items::ItemSheet;
    using cheats_tools::items::ItemType;
    using cheats_tools::items::StatKind;
    const std::vector<areas::items::ModStack> stacks{
        { .formId = 0xDF42E, .plugin = "Fallout4.esm", .localId = 0xDF42E, .name = "Hardened Combat Rifle", .equipped = true, .target = { .kind = ItemType::Weapon } },
        { .formId = 0x7B9C6, .plugin = "Fallout4.esm", .localId = 0x7B9C6, .name = "Leather Chest Piece", .equipped = true, .target = { .kind = ItemType::Armor } },
    };
    const ItemSheet rifle{ .kind = StatKind::Gun,
        .stats = { { .id = "damage", .section = "damage", .value = std::int32_t{ 60 }, .start = std::int32_t{ 33 } },
            { .id = "critDamage", .section = "damage", .value = 2.0f },
            { .id = "critCharge", .section = "damage", .value = 1.0f },
            { .id = "speed", .section = "attack", .value = 1.5f, .start = 1.0f },
            { .id = "reload", .section = "attack", .value = 1.0f },
            { .id = "capacity", .section = "attack", .value = std::int32_t{ 20 } },
            { .id = "projectiles", .section = "attack", .value = std::int32_t{ 1 } },
            { .id = "apCost", .section = "attack", .value = 25.0f },
            { .id = "spreadLeast", .section = "aim", .value = 0.0f },
            { .id = "spreadMost", .section = "aim", .value = 4.0f },
            { .id = "recoilLeast", .section = "aim", .value = 1.5f },
            { .id = "recoilMost", .section = "aim", .value = 2.5f },
            { .id = "rangeLeast", .section = "aim", .value = 7168.0f },
            { .id = "rangeMost", .section = "aim", .value = 12800.0f },
            { .id = "outOfRange", .section = "aim", .value = 0.5f },
            { .id = "weight", .section = "item", .value = 11.1f },
            { .id = "value", .section = "item", .value = std::int32_t{ 117 } } },
        .ammo = ".45 Round",
        .projectile = ".45 bullet",
        .mods = "Hardened Receiver, Short Barrel, Full Stock, Standard Sights",
        .shotsPerSecond = 7.5f };
    const ItemSheet chest{ .kind = StatKind::Armor,
        .stats = { { .id = "rating", .section = "resistances", .value = std::int32_t{ 40 }, .start = std::int32_t{ 8 } },
            { .id = "type:00060A81", .section = "resistances", .name = "Resistance, energy", .value = std::int32_t{ 13 } },
            { .id = "weight", .section = "item", .value = 4.0f },
            { .id = "value", .section = "item", .value = std::int32_t{ 50 } } } };
    const auto view = std::make_shared<areas::items::ItemStatsView>(areas::items::ItemStatsHost{ .stacks =
                                                                                                     [&stacks] {
                                                                                                         return stacks;
                                                                                                     },
        .itemName =
            [](const std::string& name) {
                return name;
            },
        .sheet =
            [&](const std::uint32_t formId, int) {
                return std::optional(formId == 0xDF42E ? rifle : chest);
            },
        .run =
            [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler&) {
            } });
    panel.setAreas({ { .id = "items", .pages = { { .id = "browser" }, { .id = "mods" }, { .id = "stats", .view = view }, { .id = "powerArmor" }, { .id = "bulk" } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 2);
    test_panel::drawFrames(panel, 3);
    const auto pointed = [&](const std::string_view key, const char* file) {
        const auto at = test_panel::targetAt("row", key);
        REQUIRE(at);
        for (int frame = 0; frame < 3; ++frame) {
            test_panel::drawFrame(panel, *at);
        }
        WARN("Saved " << test_render::saveRender(file));
    };
    pointed("damage", "items-stats");
    view->pick(1);
    test_panel::drawFrames(panel, 2);
    pointed("type:00060A81", "items-stats-armor");
}

TEST_CASE("Panel render: Items » Power armor, the vanilla sets, the ray on T-60 placed", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const std::vector<std::string> slots{ "Helmet", "Torso", "LeftArm", "RightArm", "LeftLeg", "RightLeg" };
    std::vector<cheats_tools::items::PowerArmorPiece> pieces;
    std::uint32_t formId = 0x154AB0;
    for (const auto family : { "Raider", "T45", "T51", "T60", "X01" }) {
        for (const auto& slot : slots) {
            pieces.push_back({ .formId = ++formId,
                .plugin = "Fallout4.esm",
                .localId = formId,
                .name = std::string(family) + " " + slot,
                .keywords = { "ArmorTypePower", std::string("dn_PowerArmor_") + family, "dn_PowerArmor_" + slot } });
        }
    }
    const cheats_tools::items::PowerArmorSets sets(std::move(pieces));
    const auto view = std::make_shared<areas::items::PowerArmorView>(areas::items::PowerArmorHost{ .sets =
                                                                                                       [&sets] {
                                                                                                           return &sets;
                                                                                                       },
        .run =
            [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler& onResult) {
                onResult(actions::ActionResult::done(common::formatText("items.placePowerArmor.done", "T-60 power armor")));
            } });
    panel.setAreas({ { .id = "items", .pages = { { .id = "browser" }, { .id = "mods" }, { .id = "powerArmor", .view = view }, { .id = "bulk" } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 2);
    test_panel::drawFrames(panel, 3);
    const auto at = test_panel::targetAt("row", "T60");
    REQUIRE(at);
    // a press on Place, in the value's place before the slot
    for (const auto& target : controls::targets().targets()) {
        if (target.kind == "row" && target.key == "T60") {
            const controls::SliderLayout layout;
            for (const bool pressed : { false, false, true, false, false }) {
                test_panel::drawFrame(panel, ImVec2(target.rect.Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, target.rect.GetCenter().y), pressed);
            }
            break;
        }
    }
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, ImVec2(at->x - 200.0f, at->y));
    }
    WARN("Saved " << test_render::saveRender("items-power-armor"));
}

TEST_CASE("Panel render: Items » Kits, the shipped kits, the ray on Chems added", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto defaults = f4cf::common::getEmbeddedResourceAsStringIfExists(IDR_KITS);
    REQUIRE(defaults);
    const auto read = areas::items::parseKits(*defaults);
    const auto view = std::make_shared<areas::items::KitsView>(areas::items::KitsHost{ .kits =
                                                                                           [&read] {
                                                                                               return read;
                                                                                           },
        .run =
            [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler& onResult) {
                onResult(actions::ActionResult::done(common::pluralText("items.kit.done", 61, "Chems", 61)));
            } });
    panel.setAreas({ { .id = "items", .pages = { { .id = "browser" }, { .id = "mods" }, { .id = "powerArmor" }, { .id = "kits", .view = view }, { .id = "bulk" } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 3);
    test_panel::drawFrames(panel, 3);
    for (const auto& target : controls::targets().targets()) {
        if (target.kind == "row" && target.key == areas::items::KitsView::rowKey("Chems")) {
            const controls::SliderLayout layout;
            for (const bool pressed : { false, false, true, false, false }) {
                test_panel::drawFrame(panel, ImVec2(target.rect.Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, target.rect.GetCenter().y), pressed);
            }
            for (int frame = 0; frame < 3; ++frame) {
                test_panel::drawFrame(panel, ImVec2(target.rect.Min.x + 200.0f, target.rect.GetCenter().y));
            }
            break;
        }
    }
    WARN("Saved " << test_render::saveRender("items-kits"));
}

TEST_CASE("Panel render: Player » Reputation, the shipped factions, the ray on the Minutemen", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto defaults = f4cf::common::getEmbeddedResourceAsStringIfExists(IDR_REPUTATION);
    REQUIRE(defaults);
    auto read = areas::player::parseReputation(*defaults);
    read.factions.push_back({ .name = "Mod faction", .section = "minor", .plugin = "MissingMod.esp", .localId = 0x800 });
    using cheats_tools::player::Relation;
    const auto view = std::make_shared<areas::player::ReputationView>(areas::player::ReputationHost{ .factions =
                                                                                                         [&read] {
                                                                                                             return read;
                                                                                                         },
        .loaded =
            [](const areas::player::ReputationFaction& faction) {
                return faction.plugin == "Fallout4.esm";
            },
        .relation = [](const areas::player::ReputationFaction& faction) -> std::optional<Relation> {
            return faction.name == "Gunners" || faction.name == "Raiders" ? Relation::Enemy : faction.name == "Minutemen" ? Relation::Friend : Relation::Neutral;
        },
        .byDefault = [](const areas::player::ReputationFaction& faction) -> std::optional<Relation> {
            return faction.name == "Gunners" || faction.name == "Raiders" ? Relation::Enemy : Relation::Neutral;
        },
        .run =
            [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler& onResult) {
                onResult(actions::ActionResult::done(""));
            } });
    panel.setAreas({ { .id = "player", .pages = { { .id = "cheats" }, { .id = "character" }, { .id = "perks" }, { .id = "reputation", .view = view } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 3);
    test_panel::drawFrames(panel, 3);
    for (const auto& target : controls::targets().targets()) {
        if (target.kind == "row" && target.key == areas::player::ReputationView::rowKey(read.factions[2])) {
            for (int frame = 0; frame < 3; ++frame) {
                test_panel::drawFrame(panel, ImVec2(target.rect.Min.x + 200.0f, target.rect.GetCenter().y));
            }
            break;
        }
    }
    WARN("Saved " << test_render::saveRender("player-reputation"));
}

TEST_CASE("Panel render: Actors » Companions, Piper with you and Infinite ammo on, the list open, the ray on Cait", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto defaults = f4cf::common::getEmbeddedResourceAsStringIfExists(IDR_COMPANIONS);
    REQUIRE(defaults);
    const auto read = areas::actors::parseCompanions(*defaults);
    areas::actors::CompanionList list;
    for (const auto& entry : read.companions) {
        const actions::FormRef actor{ .plugin = entry.plugin, .localId = entry.localId };
        list.companions.push_back(
            { .name = entry.name, .actor = actor, .withYou = entry.name == "Piper", .why = entry.name == "X6-88" ? common::text("companions.disabled") : std::string() });
    }
    const actions::FormRef piper{ .plugin = "Fallout4.esm", .localId = 0x2F1F };
    const auto view = std::make_shared<areas::actors::CompanionsView>(areas::actors::CompanionsHost{ .withYou =
                                                                                                         [] {
                                                                                                             return std::string("Piper");
                                                                                                         },
        .yourCompanion =
            [&piper] {
                return std::optional<areas::actors::YourCompanion>(areas::actors::YourCompanion{ .actor = piper,
                    .name = "Piper",
                    .affinity = common::formatText("companions.affinity.next", 320, 500, "Admiration"),
                    .canUnlock = true });
            },
        .cheatOn =
            [](const std::string& actionId, const actions::FormRef&) {
                return actionId == areas::actors::COMPANION_INFINITE_AMMO;
            },
        .companions =
            [&list] {
                return list;
            },
        .run =
            [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler& onResult) {
                onResult(actions::ActionResult::done(""));
            } });
    // Infinite ammo on, so the area list has its dot on Companions
    registry.add({ .id = areas::actors::COMPANION_INFINITE_AMMO,
        .actionClass = actions::ActionClass::Temporary,
        .params = { { .name = "on", .type = actions::ParamType::Bool } },
        .run =
            [](const actions::Params&) {
                return actions::ActionResult::done("Done.");
            },
        .isOn =
            [] {
                return true;
            },
        .turnOff =
            [] {
                return actions::ActionResult::done("Done.");
            } });
    panel.setAreas({ { .id = "actors", .pages = { { .id = "spawn" }, { .id = "companions", .view = view, .viewActions = { areas::actors::COMPANION_INFINITE_AMMO } } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    registry.run(areas::actors::COMPANION_INFINITE_AMMO, { { "on", true } });
    panel.openPage(0, 1);
    test_panel::drawFrames(panel, 3);
    test_panel::pressTarget(panel, "row", "section:companions");
    test_panel::drawFrames(panel, 3);
    if (const auto at = test_panel::targetAt("row", "companion:Fallout4.esm:0x79305")) {
        for (int frame = 0; frame < 3; ++frame) {
            test_panel::drawFrame(panel, ImVec2(at->x - 150.0f, at->y));
        }
    }
    WARN("Saved " << test_render::saveRender("actors-companions"));
}

TEST_CASE("Panel render: Actors » Companions, Acts on the target, a raider picked, the ray on Acts on", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto view = std::make_shared<areas::actors::CompanionsView>(areas::actors::CompanionsHost{ .withYou =
                                                                                                         [] {
                                                                                                             return std::string("Piper");
                                                                                                         },
        .yourCompanion =
            [] {
                return std::optional<areas::actors::YourCompanion>(
                    areas::actors::YourCompanion{ .name = "Raider Waster", .affinity = common::formatText("companions.affinity.next", 0, 250, "Friend"), .canUnlock = true });
            },
        .onTarget =
            [] {
                return true;
            },
        .targetBar = std::make_shared<areas::target::TargetBar>(areas::target::TargetBarHost{
            .target =
                [] {
                    return std::optional(
                        target::TargetFacts{ .formId = 0xFF001B2E, .baseId = 0x0002F1E0, .name = "Raider Waster", .plugin = "Fallout4.esm", .actor = true, .meters = 7.2f });
                },
            .openNearby =
                [] {
                } }) });
    panel.setAreas({ { .id = "actors", .pages = { { .id = "spawn" }, { .id = "companions", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 1);
    test_panel::drawFrames(panel, 3);
    test_panel::pointAt(panel, "row", "companions.actsOn");
    WARN("Saved " << test_render::saveRender("actors-companions-target"));
}

TEST_CASE("Panel render: Actors » Companions, Piper with you and hostile, Make friendly enabled, her crime faction an enemy, Cait hostile in the list, the ray on Make friendly",
    "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto defaults = f4cf::common::getEmbeddedResourceAsStringIfExists(IDR_COMPANIONS);
    REQUIRE(defaults);
    const auto read = areas::actors::parseCompanions(*defaults);
    areas::actors::CompanionList list;
    for (const auto& entry : read.companions) {
        const actions::FormRef actor{ .plugin = entry.plugin, .localId = entry.localId };
        list.companions.push_back({ .name = entry.name, .actor = actor, .withYou = entry.name == "Piper", .hostile = entry.name == "Piper" || entry.name == "Cait" });
    }
    const actions::FormRef piper{ .plugin = "Fallout4.esm", .localId = 0x2F1F };
    const auto view = std::make_shared<areas::actors::CompanionsView>(areas::actors::CompanionsHost{ .withYou =
                                                                                                         [] {
                                                                                                             return std::string("Piper");
                                                                                                         },
        .yourCompanion =
            [&piper] {
                return std::optional<areas::actors::YourCompanion>(areas::actors::YourCompanion{ .actor = piper,
                    .name = "Piper",
                    .affinity = common::formatText("companions.affinity.next", 320, 500, "Admiration"),
                    .canUnlock = true,
                    .hostile = true,
                    .crimeFaction = { .name = "CompanionCrimeFaction_Piper", .playerEnemy = true } });
            },
        .cheatOn =
            [](const std::string&, const actions::FormRef&) {
                return false;
            },
        .companions =
            [&list] {
                return list;
            },
        .run =
            [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler& onResult) {
                onResult(actions::ActionResult::done(""));
            } });
    panel.setAreas({ { .id = "actors", .pages = { { .id = "spawn" }, { .id = "companions", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 1);
    test_panel::drawFrames(panel, 3);
    test_panel::pressTarget(panel, "row", "section:companions");
    test_panel::drawFrames(panel, 3);
    if (const auto at = test_panel::targetAt("row", "companion:makeFriendly")) {
        for (int frame = 0; frame < 3; ++frame) {
            test_panel::drawFrame(panel, ImVec2(at->x - 150.0f, at->y));
        }
    }
    WARN("Saved " << test_render::saveRender("actors-companions-hostile"));
}

TEST_CASE("Panel render: Actors » Vendors, the shipped vendors by place, the ray on Arturo Rodriguez", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto defaults = f4cf::common::getEmbeddedResourceAsStringIfExists(IDR_VENDORS);
    REQUIRE(defaults);
    const auto read = areas::actors::parseVendors(*defaults);
    areas::actors::VendorList list;
    for (const auto& entry : read.vendors) {
        list.vendors.push_back({ .name = entry.name,
            .section = entry.section,
            .sells = entry.sells,
            .actor = { .plugin = entry.plugin, .localId = entry.localId },
            .inMemory = entry.section == "Diamond City",
            .hasPlace = true });
    }
    const auto view = std::make_shared<areas::actors::VendorsView>(areas::actors::VendorsHost{ .vendors =
                                                                                                   [&list] {
                                                                                                       return list;
                                                                                                   },
        .run =
            [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler& onResult) {
                onResult(actions::ActionResult::done(""));
            } });
    panel.setAreas(
        { { .id = "actors", .pages = { { .id = "spawn" }, { .id = "companions" }, { .id = "vendors", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 2);
    test_panel::drawFrames(panel, 3);
    if (const auto at = test_panel::targetAt("row", "vendor:Fallout4.esm:0x2cb9")) {
        for (int frame = 0; frame < 3; ++frame) {
            test_panel::drawFrame(panel, ImVec2(at->x - 150.0f, at->y));
        }
    }
    WARN("Saved " << test_render::saveRender("actors-vendors"));
}

TEST_CASE("Panel render: the confirmation, Cancel and the verb, the ray on Cancel", "[.render]")
{
    test_panel::PanelContext context;
    // the design's sample of a quest stage: its texts written beside a copy of the English for this test
    const auto folder = std::filesystem::temp_directory_path() / "CheatsToolsFO4VR-confirm-render";
    std::filesystem::create_directories(folder);
    test_texts::copyEnglishTo(folder);
    {
        std::ofstream english(folder / std::format("{}_en.txt", Version::PROJECT), std::ios::app | std::ios::binary);
        english << "\r\n$action.quests.setStage.confirm.title\tSet stage 40 of The Molecular Level?"
                << "\r\n$action.quests.setStage.confirm.text\tThis runs the stage's scripts. What they change stays: setting another stage does not undo it, "
                   "and Reset does not either."
                << "\r\n$action.quests.setStage.confirm.verb\tSet stage\r\n";
    }
    strings::loadTexts("en", folder);
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    registry.add({ .id = "quests.setStage", .actionClass = actions::ActionClass::Destructive, .run = [](const actions::Params&) {
                      return actions::ActionResult::done("Done.");
                  } });
    addSpawned(panel, tracker);
    panel.setAreas(frontPageAreas());
    panel.ask("quests.setStage", {});
    test_panel::drawFrames(panel, 3);
    const auto at = test_panel::targetAt("button", common::text("confirm.cancel"));
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("confirmation"));
    test_texts::loadEnglish();
}

namespace
{
    /**
     * Developer » Checkpoints as the design's preview has it: five saves of the character, the newest first, the panel's
     * other areas before it.
     */
    struct CheckpointsRender
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::shared_ptr<areas::developer::CheckpointsView> view;

        CheckpointsRender()
        {
            test_texts::loadEnglish();
            view = std::make_shared<areas::developer::CheckpointsView>(
                areas::developer::CheckpointsHost{ .read =
                                                       [] {
                                                           return session::CheckpointsRead{ .checkpoints = {
                                                                                                checkpoint("Combat test", "2026-12-06T09:41:00"),
                                                                                                checkpoint("Lighting test", "2026-12-05T20:10:00"),
                                                                                                checkpoint("Weapons range", "2026-12-02T18:05:00"),
                                                                                                checkpoint("Sanctuary Hills settlement test", "2026-12-01T11:02:00"),
                                                                                                checkpoint("Corvega Assembly Plant", "2026-11-28T09:41:00"),
                                                                                            } };
                                                       },
                    .playerId =
                        [] {
                            return std::string("8B197FC5");
                        },
                    .saves =
                        [] {
                            return std::vector<std::string>{ "Combat test (_8B197FC5)",
                                "Lighting test (_8B197FC5)",
                                "Weapons range (_8B197FC5)",
                                "Sanctuary Hills settlement test (_8B197FC5)",
                                "Corvega Assembly Plant (_8B197FC5)" };
                        },
                    .run =
                        [this](const std::string& id, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                            panel.runRow(id, params, std::move(onResult));
                        } });
            registry.add({ .id = areas::developer::DELETE_CHECKPOINT,
                .actionClass = actions::ActionClass::Destructive,
                .params = { { .name = "save", .type = actions::ParamType::String } },
                .run = [](const actions::Params&) {
                    return actions::ActionResult::done("Deleted.");
                } });
            panel.setAreas({ { .id = "favorites", .pages = { { .id = "favorites" } }, .onePage = true },
                { .id = "items", .pages = { { .id = "browser" } } },
                { .id = "player", .pages = { { .id = "cheats" } } },
                { .id = "navigation", .pages = { { .id = "markers" } } },
                { .id = "world", .pages = { { .id = "time" } } },
                { .id = "actors", .pages = { { .id = "spawn" } } },
                { .id = "developer", .pages = { { .id = "console" }, { .id = "checkpoints", .view = view } } } });
            panel.openPage(6, 1);
            test_panel::drawFrames(panel, 3);
        }

        static session::Checkpoint checkpoint(const std::string& name, const std::string& saved)
        {
            return { .name = name, .playerId = "8B197FC5", .place = "Corvega Assembly Plant", .gameTime = "2287-10-23T21:14", .saved = saved };
        }
    };
}

TEST_CASE("Panel render: Developer » Checkpoints, five saves, the ray on Combat test", "[.render]")
{
    CheckpointsRender render;
    const auto at = test_panel::targetAt("row", "checkpoint:Combat test (_8B197FC5)");
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(render.panel, ImVec2(at->x - 200.0f, at->y));
    }
    WARN("Saved " << test_render::saveRender("developer-checkpoints"));
}

TEST_CASE("Panel render: Developer » Checkpoints, Delete on Combat test asking, the ray on Cancel", "[.render]")
{
    CheckpointsRender render;
    test_panel::pressTarget(render.panel, "button", "checkpoint:Combat test (_8B197FC5)/Delete");
    REQUIRE(render.panel.confirmation());
    test_panel::drawFrames(render.panel, 3);
    const auto at = test_panel::targetAt("button", common::text("confirm.cancel"));
    REQUIRE(at);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(render.panel, *at);
    }
    WARN("Saved " << test_render::saveRender("developer-checkpoints-delete"));
}

namespace
{
    /**
     * Developer » Debug views and Damage as the design's previews have them, over stand-in actions: the page's rows from
     * the Developer module, Kinds a stepper over the kinds, Within a slider over its stops, the switches as the test sets
     * them; Damage's view over a list of hits.
     */
    struct DebugViewsSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::map<std::string, bool> on;
        std::vector<areas::developer::debugviews::HitLine> hits;
        std::shared_ptr<areas::developer::debugviews::DamageView> damage;

        explicit DebugViewsSetup(const std::size_t page)
        {
            test_texts::loadEnglish();
            actions::ActionRegistry moduleRegistry;
            actions::SessionTracker moduleTracker{ moduleRegistry };
            ui::ToolPanel modulePanel{ moduleRegistry, moduleTracker };
            const auto modules = areas::makeModules({ .registry = moduleRegistry, .tracker = moduleTracker, .panel = modulePanel });
            const auto shown = areas::panelAreas(modules);
            const auto developer = std::ranges::find(shown, std::string("developer"), &ui::Area::id);
            REQUIRE(developer != shown.end());
            const auto views = std::ranges::find(developer->pages, std::string("debugViews"), &ui::Page::id);
            REQUIRE(views != developer->pages.end());
            for (const auto id : { "debug.bounds",
                     "debug.axes",
                     "debug.names",
                     "debug.markers",
                     "debug.volumes",
                     "debug.precombined",
                     "debug.missingModels",
                     "debug.collisionStatic",
                     "debug.collisionPhysics",
                     "debug.collisionAnimated",
                     "debug.collisionZones",
                     "debug.skeleton",
                     "debug.boneNames",
                     "debug.damage",
                     "debug.damageTaken" }) {
                addSwitch(id);
            }
            addValue("debug.kinds",
                { .value = 0.0f,
                    .min = 0.0f,
                    .max = 6.0f,
                    .detail = "(Default: All but statics)",
                    .choices = { "All but statics", "Actors", "Items", "Doors and containers", "Activators and furniture", "Statics", "All" },
                    .dropdown = true });
            addValue("debug.within",
                { .value = 10.0f,
                    .min = 2.0f,
                    .max = 50.0f,
                    .detail = "(Default: 10 m) Drawing the nearest 200 of 304.",
                    .stops = { 2.0f, 5.0f, 10.0f, 25.0f, 50.0f },
                    .text = [](const float value) {
                        return std::format("{} m", static_cast<int>(value));
                    } });
            damage = std::make_shared<areas::developer::debugviews::DamageView>(areas::developer::debugviews::DamageHost{ .on =
                                                                                                                              [this](const std::string& id) {
                                                                                                                                  return on[id];
                                                                                                                              },
                .hits =
                    [this] {
                        return hits;
                    },
                .run =
                    [this](const std::string& id, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                        panel.runRow(id, params, std::move(onResult));
                    } });
            panel.setAreas({ { .id = "favorites", .pages = { { .id = "favorites" } }, .onePage = true },
                { .id = "items", .pages = { { .id = "browser" } } },
                { .id = "player", .pages = { { .id = "cheats" } } },
                { .id = "navigation", .pages = { { .id = "markers" } } },
                { .id = "world", .pages = { { .id = "time" } } },
                { .id = "actors", .pages = { { .id = "spawn" } } },
                { .id = "developer",
                    .pages = { { .id = "console" },
                        { .id = "checkpoints" },
                        *views,
                        { .id = "damage", .view = damage, .viewActions = { "debug.damage", "debug.damageTaken" } } } } });
            panel.openPage(6, page);
            test_panel::drawFrames(panel, 3);
        }

        void addSwitch(const std::string& id)
        {
            registry.add({ .id = id,
                .actionClass = actions::ActionClass::Temporary,
                .params = { { .name = "on", .type = actions::ParamType::Bool } },
                .run =
                    [this, id](const actions::Params& params) {
                        on[id] = params.getBool("on");
                        return actions::ActionResult::done("Switched.");
                    },
                .isOn =
                    [this, id] {
                        return on[id];
                    },
                .turnOff =
                    [this, id] {
                        on[id] = false;
                        return actions::ActionResult::done("Off.");
                    } });
        }

        void addValue(const std::string& id, actions::ValueSpec spec)
        {
            registry.add({ .id = id,
                .actionClass = actions::ActionClass::Persistent,
                .params = { { .name = "value", .type = actions::ParamType::Int } },
                .run =
                    [](const actions::Params&) {
                        return actions::ActionResult::done("Set.");
                    },
                .favorite = false,
                .recent = false,
                .readValue =
                    [spec] {
                        return std::optional(spec);
                    } });
        }
    };
}

TEST_CASE("Panel render: Developer » Debug views, Reference bounds and names on, the ray on Within", "[.render]")
{
    DebugViewsSetup setup(2);
    setup.on["debug.bounds"] = true;
    setup.on["debug.names"] = true;
    test_panel::pointAt(setup.panel, "row", "debug.within");
    WARN("Saved " << test_render::saveRender("developer-debug-views"));
}

TEST_CASE("Panel render: Developer » Debug views, scrolled to what the player never sees and the target", "[.render]")
{
    DebugViewsSetup setup(2);
    setup.on["debug.markers"] = true;
    setup.on["debug.skeleton"] = true;
    for (auto* window : GImGui->Windows) {
        if (std::string_view(window->Name).find("Content") != std::string_view::npos) {
            ImGui::SetScrollY(window, window->ScrollMax.y);
        }
    }
    test_panel::drawFrames(setup.panel, 2);
    test_panel::pointAt(setup.panel, "row", "debug.boneNames");
    WARN("Saved " << test_render::saveRender("developer-debug-views-unseen"));
}

TEST_CASE("Panel render: Developer » Debug views, scrolled to the collision, the still one's shapes on", "[.render]")
{
    DebugViewsSetup setup(2);
    setup.on["debug.collisionStatic"] = true;
    for (auto* window : GImGui->Windows) {
        if (std::string_view(window->Name).find("Content") != std::string_view::npos) {
            ImGui::SetScrollY(window, window->ScrollMax.y - 180.0f);
        }
    }
    test_panel::drawFrames(setup.panel, 2);
    test_panel::pointAt(setup.panel, "row", "debug.collisionStatic");
    WARN("Saved " << test_render::saveRender("developer-debug-views-collision"));
}

TEST_CASE("Panel render: Developer » Damage, the readout and Hits you take on with four hits, the ray on the switch", "[.render]")
{
    DebugViewsSetup setup(3);
    // turned on as the switches do, so the tracker lists them and the area list has its dot on Damage
    setup.registry.run("debug.damage", { { "on", true } });
    setup.registry.run("debug.damageTaken", { { "on", true } });
    setup.hits = { { .who = "Raider Psycho", .damage = "12 over 4 s", .detail = "no hit: fire, poison or bleeding" },
        { .who = "Raider Waster, head",
            .damage = "34 of 41 \u00b7 7 resisted \u00b7 crit \u00b7 killed",
            .detail = "Pipe Pistol \u00b7 41 physical \u00b7 limb 68 \u00b7 crit \u00d72" },
        { .who = "Raider Waster", .damage = "96 of 104 \u00b7 8 resisted \u00b7 8 hits", .detail = "Combat Shotgun \u00b7 104 physical \u00b7 limb 96" },
        { .who = "You, left arm", .damage = "12 of 16 \u00b7 4 resisted \u00b7 25% blocked", .detail = "Laser Musket \u00b7 4 physical, 12 energy \u00b7 limb 9" },
        { .who = "Mirelurk, right leg", .damage = "22 of 22 \u00b7 sneak", .detail = "Hunting Rifle \u00b7 22 physical \u00b7 limb 40 \u00b7 sneak \u00d72.5" } };
    test_panel::pointAt(setup.panel, "row", "debug.damage");
    WARN("Saved " << test_render::saveRender("developer-damage"));
}

TEST_CASE("Panel render: Developer » Damage, the readout off with no hits", "[.render]")
{
    DebugViewsSetup setup(3);
    test_panel::drawFrames(setup.panel, 3);
    WARN("Saved " << test_render::saveRender("developer-damage-off"));
}

namespace
{
    /**
     * Target » Nearby as in a street with raiders: a pick, or none, over actors, items, a door and a container.
     */
    struct NearbySetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::optional<target::TargetFacts> picked;
        std::shared_ptr<areas::target::NearbyView> view;

        explicit NearbySetup(std::optional<target::TargetFacts> pick)
            : picked(std::move(pick))
        {
            test_texts::loadEnglish();
            const auto bar = std::make_shared<areas::target::TargetBar>(areas::target::TargetBarHost{ .target = [this] {
                return picked;
            } });
            view = std::make_shared<areas::target::NearbyView>(areas::target::NearbyHost{ .picked =
                                                                                              [this] {
                                                                                                  return picked ? picked->formId : 0u;
                                                                                              },
                .scan =
                    [] {
                        return std::optional(std::vector<target::NearbyRecord>{
                            { .formId = 0xFF001B2E, .baseId = 0x0002F1E0, .recordType = "NPC_", .name = "Raider Waster", .meters = 7.2f },
                            { .formId = 0x0001A4D7, .baseId = 0x00019FD9, .recordType = "NPC_", .name = "Preston Garvey", .meters = 3.1f },
                            { .formId = 0xFF00A3C1, .baseId = 0x000DF42E, .recordType = "WEAP", .name = "Combat Rifle", .meters = 2.4f },
                            { .formId = 0x0010C4D1, .baseId = 0x0001F66A, .recordType = "AMMO", .name = "10mm Rounds", .meters = 5.8f, .disabled = true },
                            { .formId = 0x000F1C22, .baseId = 0x0002AF3C, .recordType = "DOOR", .meters = 6.0f },
                            { .formId = 0x000F1C40, .baseId = 0x000210A1, .recordType = "CONT", .name = "Toolbox With A Name Too Long For Its Row In The List", .meters = 8.3f } });
                    } });
            view->setFilter({ .disabledToo = true });
            panel.setAreas({ { .id = "actors", .pages = { { .id = "spawn" } } },
                { .id = "target", .pages = { { .id = "nearby", .view = view, .pinned = bar } } },
                { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(1, 0);
            test_panel::drawFrames(panel, 3);
        }
    };
}

TEST_CASE("Panel render: Target » Nearby, nothing picked, the ray on a raider", "[.render]")
{
    NearbySetup setup(std::nullopt);
    test_panel::pointAt(setup.panel, "row", "FF001B2E");
    WARN("Saved " << test_render::saveRender("target-nearby-none"));
}

TEST_CASE("Panel render: Target » Nearby, an actor picked, the ray on Clear", "[.render]")
{
    NearbySetup setup(target::TargetFacts{ .formId = 0xFF001B2E, .baseId = 0x0002F1E0, .name = "Raider Waster", .plugin = "Fallout4.esm", .actor = true, .meters = 7.2f });
    test_panel::pointAt(setup.panel, "button", "target.clear");
    WARN("Saved " << test_render::saveRender("target-nearby-actor"));
}

TEST_CASE("Panel render: Target » Nearby, a quest-critical actor picked, the ray on its row", "[.render]")
{
    NearbySetup setup(target::TargetFacts{ .formId = 0x0001A4D7,
        .baseId = 0x00019FD9,
        .name = "Preston Garvey",
        .plugin = "Fallout4.esm",
        .actor = true,
        .meters = 3.1f,
        .care = target::Care::QuestCritical });
    test_panel::pointAt(setup.panel, "row", "0001A4D7");
    WARN("Saved " << test_render::saveRender("target-nearby-quest"));
}

TEST_CASE("Panel render: Target » Nearby, a disabled rifle the mod spawned picked", "[.render]")
{
    NearbySetup setup(target::TargetFacts{ .formId = 0xFF00A3C1, .baseId = 0x000DF42E, .name = "Combat Rifle", .plugin = "Fallout4.esm", .spawned = true, .disabled = true });
    WARN("Saved " << test_render::saveRender("target-nearby-spawned"));
}

namespace
{
    /**
     * Target » Actions with its rows as the Target module gives them. With nothing picked they run their own checks; a pick
     * is a stand-in's: `why` says of an action why it cannot run, empty where it can, and `values` its value.
     */
    struct TargetActionsSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry realRegistry;
        actions::SessionTracker realTracker{ realRegistry };
        ui::ToolPanel realPanel{ realRegistry, realTracker };
        std::vector<std::unique_ptr<areas::AreaModule>> modules = areas::makeModules({ .registry = realRegistry, .tracker = realTracker, .panel = realPanel });
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };

        TargetActionsSetup(std::optional<target::TargetFacts> pick, const std::function<std::string(const std::string& id)>& why,
            const std::map<std::string, actions::ValueSpec>& values, const std::string& pageId = "actions")
        {
            test_texts::loadEnglish();
            for (const auto* action : realRegistry.actions()) {
                if (!action->id.starts_with("target.")) {
                    continue;
                }
                auto copy = *action;
                // the registry adds a destructive action's confirm itself
                std::erase_if(copy.params, [](const actions::ParamDef& param) {
                    return param.name == actions::CONFIRM_PARAM;
                });
                if (pick && copy.check) {
                    copy.check = [text = why(copy.id)](const actions::Params&) {
                        return text;
                    };
                }
                if (pick && copy.readValue) {
                    const auto value = values.find(copy.id);
                    copy.readValue = [spec = value == values.end() ? actions::ValueSpec{ .enabled = false, .toggle = true } : value->second] {
                        return std::optional(spec);
                    };
                }
                if (pick && copy.isOn) {
                    copy.isOn = [on = values.contains(copy.id) && values.at(copy.id).value > 0.5f] {
                        return on;
                    };
                }
                registry.add(std::move(copy));
            }
            const auto shown = areas::panelAreas(modules);
            auto area = *std::ranges::find(shown, "target", &ui::Area::id);
            const auto shownPage = std::ranges::find(area.pages, pageId, &ui::Page::id);
            auto& page = *shownPage;
            page.pinned = std::make_shared<areas::target::TargetBar>(areas::target::TargetBarHost{ .target =
                                                                                                       [pick] {
                                                                                                           return pick;
                                                                                                       },
                .openNearby =
                    [] {
                    } });
            if (pick && pick->actor) {
                for (auto& row : page.rows) {
                    if (row.note) {
                        row.note = [] {
                            return common::formatText("target.health", "Raider Waster", 85, 120);
                        };
                    }
                }
            }
            panel.setAreas({ { .id = "actors", .pages = { { .id = "spawn" } } }, area, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(1, static_cast<std::size_t>(shownPage - area.pages.begin()));
            test_panel::drawFrames(panel, 3);
        }
    };

    /**
     * The raider the target's pages are drawn with, and the target bar of it.
     */
    target::TargetFacts raider()
    {
        return { .formId = 0xFF001B2E, .baseId = 0x0002F1E0, .name = "Raider Waster", .plugin = "Fallout4.esm", .actor = true, .meters = 7.2f };
    }

    std::shared_ptr<areas::target::TargetBar> raiderBar()
    {
        return std::make_shared<areas::target::TargetBar>(areas::target::TargetBarHost{ .target =
                                                                                            [] {
                                                                                                return std::optional(raider());
                                                                                            },
            .openNearby =
                [] {
                } });
    }

    /**
     * The Target area's pages with a view on one of them, which the others only name in the area list.
     */
    std::vector<ui::Page> targetPages(const std::string& id, std::shared_ptr<ui::PageView> view)
    {
        std::vector<ui::Page> pages;
        for (const char* page : { "nearby", "actions", "actor", "factions", "inventory", "effects", "animations", "actorValues", "inspect" }) {
            pages.push_back({ .id = page });
            if (id == page) {
                pages.back().view = view;
                pages.back().pinned = raiderBar();
            }
        }
        return pages;
    }
}

TEST_CASE("Panel render: Target » Actor, a raider picked, the ray on Aggression", "[.render]")
{
    const auto spec = [](const float value, const std::string& key, const int levels) {
        std::vector<std::string> choices;
        for (int level = 0; level < levels; ++level) {
            choices.push_back(common::text(key + "." + std::to_string(level)));
        }
        return actions::ValueSpec{ .value = value, .max = static_cast<float>(levels - 1), .choices = std::move(choices), .dropdown = true };
    };
    test_texts::loadEnglish();
    TargetActionsSetup setup(
        raider(),
        [](const std::string&) {
            return std::string();
        },
        { { "target.teammate", { .value = 0.0f, .toggle = true } },
            { "target.noAI", { .value = 1.0f, .toggle = true } },
            { "target.aggression", spec(1.0f, "target.aggression", 4) },
            { "target.confidence", spec(3.0f, "target.confidence", 5) },
            { "target.assistance", spec(1.0f, "target.assistance", 3) },
            { "target.size", { .value = 1.0f, .min = 0.1f, .max = 5.0f, .step = 0.1f, .decimals = 1, .unit = "\u00D7" } } },
        "actor");
    test_panel::pressTarget(setup.panel, "row", "section:withYou");
    test_panel::drawFrames(setup.panel, 2);
    test_panel::pointAt(setup.panel, "row", "target.aggression");
    WARN("Saved " << test_render::saveRender("target-actor"));
}

TEST_CASE("Panel render: Target » Factions, a raider's, then every faction and how it treats you", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const std::vector<std::string> names{ "AtomCatsFaction",
        "BrotherhoodofSteelFaction",
        "GunnerFaction",
        "InstituteFaction",
        "MinutemenFaction",
        "PlayerFaction",
        "RaiderFaction",
        "RaiderFriendFaction",
        "RailroadFaction",
        "SuperMutantFaction" };
    std::vector<records::ListedRecord> listed;
    for (std::size_t place = 0; place < names.size(); ++place) {
        const auto id = static_cast<std::uint32_t>(0x1CBE7 + place);
        listed.push_back({ .formId = id, .localId = id, .editorId = names[place], .name = names[place] == "RaiderFaction" ? "Raider" : "" });
    }
    const records::RecordIndex index{ { "Fallout4.esm" }, std::move(listed) };
    const auto view = std::make_shared<areas::target::FactionsView>(areas::target::FactionsHost{ .index =
                                                                                                     [&] {
                                                                                                         return &index;
                                                                                                     },
        .actor =
            [] {
                return 0xFF001B2Eu;
            },
        .actorName =
            [] {
                return std::string("Raider Waster");
            },
        .whyNoActor =
            [] {
                return std::string();
            },
        .rank =
            [](const records::ListedRecord& faction) {
                return std::optional(faction.editorId.starts_with("Raider") ? 0 : -1);
            },
        .relation =
            [](const records::ListedRecord& faction) {
                using enum player::Relation;
                const auto& id = faction.editorId;
                return std::optional(id.starts_with("Raider") || id.starts_with("Gunner") || id.starts_with("Super") ? Enemy : id.starts_with("Minute") ? Friend : Neutral);
            } });
    panel.setAreas({ { .id = "actors", .pages = { { .id = "spawn" } } },
        { .id = "target", .pages = targetPages("factions", view) },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(1, 3);
    test_panel::drawFrames(panel, 3);
    test_panel::pointAt(panel, "row", "Fallout4.esm:0x1CBED");
    WARN("Saved " << test_render::saveRender("target-factions"));

    view->setShowAll(true);
    view->setRelations(true);
    test_panel::drawFrames(panel, 3);
    test_panel::pointAt(panel, "row", "Fallout4.esm:0x1CBE8");
    WARN("Saved " << test_render::saveRender("target-factions-relations"));
}

TEST_CASE("Panel render: Target » Inventory, what a raider carries, the ray on a bat", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    using enum items::ItemType;
    const std::vector<areas::target::CarriedItem> carried{
        { .formId = 0x00024F55, .type = Weapon, .name = "Pipe Pistol", .plugin = "Fallout4.esm", .equipped = true, .equippable = true },
        { .formId = 0x000FE269, .type = Weapon, .name = "Baseball Bat", .plugin = "Fallout4.esm", .equippable = true },
        { .formId = 0x0018E3F7, .type = Armor, .name = "Raider Leathers", .plugin = "Fallout4.esm", .equipped = true, .equippable = true },
        { .formId = 0x00023742, .type = Armor, .name = "Leather Chest Piece", .plugin = "Fallout4.esm", .equippable = true },
        { .formId = 0x0004CE87, .type = Ammo, .name = ".38 Round", .plugin = "Fallout4.esm", .count = 24 },
        { .formId = 0x00023736, .type = Aid, .name = "Stimpak", .plugin = "Fallout4.esm", .count = 2 },
        { .formId = 0x000866A5, .type = Key, .name = "Corvega Key", .plugin = "Fallout4.esm", .quest = true },
    };
    const auto view = std::make_shared<areas::target::InventoryView>(areas::target::InventoryHost{ .picked =
                                                                                                       [] {
                                                                                                           return 0xFF001B2Eu;
                                                                                                       },
        .items =
            [&] {
                return std::optional(carried);
            } });
    panel.setAreas({ { .id = "actors", .pages = { { .id = "spawn" } } },
        { .id = "target", .pages = targetPages("inventory", view) },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(1, 4);
    test_panel::drawFrames(panel, 3);
    test_panel::pointAt(panel, "row", "000FE269:0");
    WARN("Saved " << test_render::saveRender("target-inventory"));
}

TEST_CASE("Panel render: Target » Effects, the effects on a raider, then every spell, the ray on one", "[.render]")
{
    using cheats_tools::effects::ActiveEffect;
    using cheats_tools::effects::SpellHold;
    using cheats_tools::effects::SpellKind;
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const std::vector<ActiveEffect> effects{ { .number = 4,
                                                 .formId = 0x00058AA7,
                                                 .name = "Slow Time",
                                                 .sourceId = 0x00058AA6,
                                                 .sourceName = "Jet",
                                                 .sourcePlugin = "Fallout4.esm",
                                                 .magnitude = 0.33f,
                                                 .secondsLeft = 9.4f },
        { .number = 6,
            .formId = 0x0002C5F9,
            .name = "Fortify Strength",
            .sourceId = 0x000366C5,
            .sourceName = "Buffout",
            .sourcePlugin = "Fallout4.esm",
            .magnitude = 2.0f,
            .secondsLeft = 412.0f },
        { .number = 7,
            .formId = 0x001A56B8,
            .name = "crRadiationImmunity",
            .sourceId = 0x001A56B7,
            .sourceName = "crRadiationImmunityAb",
            .sourcePlugin = "Fallout4.esm",
            .magnitude = 100.0f,
            .hasConditions = true } };
    const records::RecordIndex index{ { "Fallout4.esm", "DLCCoast.esm" },
        { { .formId = 0x0002C5F8, .plugin = 0, .localId = 0x2C5F8, .editorId = "abFortifyStrength", .name = "Fortify Strength" },
            { .formId = 0x001A56B7, .plugin = 0, .localId = 0x1A56B7, .editorId = "crRadiationImmunityAb" },
            { .formId = 0x0004F6DB, .plugin = 0, .localId = 0x4F6DB, .editorId = "MQ206TeleportSpell" },
            { .formId = 0x00023B3F, .plugin = 0, .localId = 0x23B3F, .editorId = "RestoreHealthPlayer", .name = "Restore Health" },
            { .formId = 0x03004B2C, .plugin = 1, .localId = 0x4B2C, .editorId = "DLC03_FogCrawlerAbility" } } };
    const auto view = std::make_shared<areas::effects::EffectsView>(areas::effects::EffectsHost{ .endEffect = "target.endEffect",
        .setSpell = "target.setSpell",
        .castSpell = "target.castSpell",
        .index =
            [&] {
                return &index;
            },
        .kindOf =
            [](const records::ListedRecord& listed) {
                return listed.editorId.starts_with("R") || listed.editorId.starts_with("M") ? SpellKind::Spell : SpellKind::Ability;
            },
        .actor =
            [] {
                return 0xFF001B2Eu;
            },
        .whyNoActor =
            [] {
                return std::string();
            },
        .effects =
            [&] {
                return effects;
            },
        .holdOf =
            [](const records::ListedRecord& listed) {
                return std::optional(listed.editorId.starts_with("cr") ? SpellHold::Record : listed.editorId.starts_with("ab") ? SpellHold::Own : SpellHold::None);
            },
        .castable =
            [](const records::ListedRecord& listed) {
                return listed.editorId.starts_with("R");
            } });
    panel.setAreas(
        { { .id = "actors", .pages = { { .id = "spawn" } } }, { .id = "target", .pages = targetPages("effects", view) }, { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(1, 5);
    test_panel::drawFrames(panel, 3);
    test_panel::pointAt(panel, "row", "effect:4-00058AA6-0");
    WARN("Saved " << test_render::saveRender("target-effects"));

    view->setShow(areas::effects::EffectsView::Show::All);
    test_panel::drawFrames(panel, 3);
    test_panel::pointAt(panel, "row", "spell:Fallout4.esm:0x1A56B7");
    WARN("Saved " << test_render::saveRender("target-effects-spells"));
}

TEST_CASE("Panel render: Target » Actions, nothing picked, the ray on Go to it", "[.render]")
{
    TargetActionsSetup setup(std::nullopt, {}, {});
    test_panel::pointAt(setup.panel, "row", "target.goTo");
    WARN("Saved " << test_render::saveRender("target-actions-none"));
}

TEST_CASE("Panel render: Target » Actions, a raider picked, Any target folded, the ray on Damage", "[.render]")
{
    TargetActionsSetup setup(target::TargetFacts{ .formId = 0xFF001B2E, .baseId = 0x0002F1E0, .name = "Raider Waster", .plugin = "Fallout4.esm", .actor = true, .meters = 7.2f },
        [](const std::string& id) {
            return id == "target.resurrect" ? common::formatText("target.isAlive", "Raider Waster") : id == "target.unlock" ? std::string("no lock") : std::string();
        },
        { { "target.enabled", { .value = 1.0f, .toggle = true } },
            { "target.essential", { .value = 0.0f, .toggle = true } },
            { "target.invulnerable", { .value = 0.0f, .toggle = true } } });
    test_panel::pressTarget(setup.panel, "row", "section:any");
    test_panel::drawFrames(setup.panel, 2);
    test_panel::pointAt(setup.panel, "row", "target.damage");
    WARN("Saved " << test_render::saveRender("target-actions-actor"));
}

TEST_CASE("Panel render: Target » Actions, a toolbox picked, Any target and An actor folded, the ray on Lock", "[.render]")
{
    const auto spec = [](const float value, std::vector<std::string> choices) {
        const auto last = static_cast<float>(choices.size() - 1);
        return actions::ValueSpec{ .value = value, .max = last, .choices = std::move(choices), .dropdown = true };
    };
    TargetActionsSetup setup(target::TargetFacts{ .formId = 0x000F1C40, .baseId = 0x000210A1, .name = "Toolbox", .plugin = "Fallout4.esm", .meters = 8.3f },
        [](const std::string& id) {
            return id == "target.heal" || id == "target.damage" || id == "target.kill" || id == "target.resurrect" ? std::string("Toolbox is no actor.") : std::string();
        },
        { { "target.enabled", { .value = 1.0f, .toggle = true } },
            { "target.lock", spec(2.0f, { "Unlocked", "Novice", "Advanced", "Expert", "Master", "Needs a key" }) },
            { "target.owner", spec(0.0f, { "Nobody", "You", "Covenant" }) } });
    test_panel::pressTarget(setup.panel, "row", "section:any");
    test_panel::drawFrames(setup.panel, 2);
    test_panel::pressTarget(setup.panel, "row", "section:actor");
    test_panel::drawFrames(setup.panel, 2);
    test_panel::pointAt(setup.panel, "row", "target.lock");
    WARN("Saved " << test_render::saveRender("target-actions-thing"));
}

TEST_CASE("Panel render: Target » Inspect, a raider picked, the ray on Changed by", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto view = std::make_shared<areas::target::InspectView>(
        [] {
            return std::optional(std::vector<target::InspectSection>{ { .id = "reference",
                                                                          .lines = { { .id = "name", .value = "Raider Waster" },
                                                                              { .id = "reference", .value = "001C8A6E" },
                                                                              { .id = "base", .value = "0001E5F4", .note = "EncRaider01Template" },
                                                                              { .id = "definedBy", .value = "Fallout4.esm" },
                                                                              { .id = "changedBy", .value = "Unofficial Fallout 4 Patch.esp" },
                                                                              { .id = "cell", .value = "Corvega Assembly Plant", .note = "exterior -3, -2" },
                                                                              { .id = "position", .value = "-11 482.0, 3 917.4, 1 422.8" },
                                                                              { .id = "rotation", .value = "0.0\u00B0, 0.0\u00B0, 212.0\u00B0" },
                                                                              { .id = "flags", .value = "Enabled, not persistent" } } },
                { .id = "actor",
                    .lines = { { .id = "package", .value = "RaiderSandboxCorvega", .note = "0010C3A2" },
                        { .id = "fights", .value = "Nobody" },
                        { .id = "holds", .value = "Pipe Pistol", .note = "00024F55" } } },
                { .id = "base",
                    .lines = { { .id = "formId", .value = "0001E5F4", .note = "EncRaider01Template" },
                        { .id = "definedBy", .value = "Fallout4.esm" },
                        { .id = "type", .value = "NPC_" },
                        { .id = "race", .value = "HumanRace", .note = "00013746" },
                        { .id = "keywords", .value = "ActorTypeHuman, ActorTypeNPC" } } } });
        },
        [] {
            return 0x001C8A6Eu;
        },
        [](std::uint32_t) {
            return std::vector<f4cf::game::AttachedScript>{};
        });
    panel.setAreas(
        { { .id = "actors", .pages = { { .id = "spawn" } } }, { .id = "target", .pages = targetPages("inspect", view) }, { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(1, 8);
    test_panel::drawFrames(panel, 3);
    // a line is no target: the fifth is under the bar and the heading
    const auto nearby = test_panel::targetAt("button", "target.nearby");
    REQUIRE(nearby);
    for (int frame = 0; frame < 3; ++frame) {
        test_panel::drawFrame(panel, ImVec2(nearby->x - 300.0f, nearby->y + 232.0f));
    }
    WARN("Saved " << test_render::saveRender("target-inspect"));
}

TEST_CASE("Panel render: Target » Inspect, a workbench's scripts, one open, the ray on a property", "[.render]")
{
    using Kind = f4cf::game::ScriptValue::Kind;
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto view = std::make_shared<areas::target::InspectView>(
        [] {
            return std::optional(std::vector<target::InspectSection>{
                { .id = "reference",
                    .lines = { { .id = "name", .value = "Workshop" }, { .id = "reference", .value = "000250FE" }, { .id = "definedBy", .value = "Fallout4.esm" } } },
                { .id = "base", .lines = { { .id = "formId", .value = "000C1AEB", .note = "WorkshopWorkbench" }, { .id = "type", .value = "CONT" } } } });
        },
        [] {
            return 0x000250FEu;
        },
        [](std::uint32_t) {
            return std::vector<f4cf::game::AttachedScript>{ { .name = "WorkshopScript",
                .state = "Ready",
                .variables = { { .name = "MinProductivity", .value = { .kind = Kind::Decimal, .decimal = 0.25f } },
                    { .name = "OwnedByPlayer", .property = true, .value = { .kind = Kind::Switch, .on = true } },
                    { .name = "WorkshopParent",
                        .property = true,
                        .value = { .kind = Kind::Object,
                            .text = "WorkshopParentScript",
                            .owner = { .formId = 0x0002058E },
                            .ownerName = "WorkshopParent",
                            .ownerPlugin = "Fallout4.esm" } },
                    { .name = "MyMapMarker", .property = true } } } };
        });
    panel.setAreas(
        { { .id = "actors", .pages = { { .id = "spawn" } } }, { .id = "target", .pages = targetPages("inspect", view) }, { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(1, 8);
    test_panel::drawFrames(panel, 3);
    test_panel::pressTarget(panel, "row", "section:script:0");
    test_panel::drawFrames(panel, 2);
    test_panel::pointAt(panel, "row", "script:0:3");
    WARN("Saved " << test_render::saveRender("target-inspect-scripts"));
}

namespace
{
    /**
     * Developer » Leveled lists as the design's preview has it: lists of three plugins, and the page of LL_Raider_Weapon_Pipe,
     * two lists in it and four weapons, one a script added.
     */
    struct LeveledListsSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        lists::LeveledIndex index{ { "Fallout4.esm", "DLCCoast.esm", "TacticalPipes.esp" },
            { { .formId = 0x0001ED2F, .plugin = 0, .localId = 0x1ED2F, .editorId = "LL_Ammo_38", .kind = lists::ListKind::Items },
                { .formId = 0x000A5D5C, .plugin = 0, .localId = 0xA5D5C, .editorId = "LL_Ammo_Any_Fragment", .kind = lists::ListKind::Items },
                { .formId = 0x0002D5A1, .plugin = 0, .localId = 0x2D5A1, .editorId = "LL_Raider_Weapon_Pipe", .kind = lists::ListKind::Items },
                { .formId = 0x07000801, .plugin = 2, .localId = 0x801, .editorId = "TP_LL_PipeSuppressed", .kind = lists::ListKind::Items },
                { .formId = 0x000F1CA3, .plugin = 0, .localId = 0xF1CA3, .editorId = "LCharRaiderMelee", .kind = lists::ListKind::Npcs },
                { .formId = 0x0300A1B2, .plugin = 1, .localId = 0xA1B2, .editorId = "DLC03_LCharTrapperGun", .kind = lists::ListKind::Npcs } } };
        lists::LeveledFacts facts{ .formId = 0x0002D5A1,
            .editorId = "LL_Raider_Weapon_Pipe",
            .plugin = "Fallout4.esm",
            .localId = 0x2D5A1,
            .chanceNone = 10,
            .chanceGlobal = "LL_RaiderWeapon_None",
            .allLevels = true,
            .eachInCount = true,
            .entries = { { .formId = 0x0001ED2F, .name = "LL_Ammo_38", .level = 1, .count = 24, .isList = true },
                { .formId = 0x00024F55, .name = "Pipe Gun", .level = 1, .count = 1 },
                { .formId = 0x00014831, .name = "Pipe Revolver", .level = 1, .count = 1 },
                { .formId = 0x07000801, .name = "TP_LL_PipeSuppressed", .level = 5, .count = 1, .chanceNone = 50, .byScript = true, .isList = true },
                { .formId = 0x07000F99, .name = "Tactical Pipe Rifle", .level = 5, .count = 1, .chanceNone = 25, .byScript = true },
                { .formId = 0x00014F13, .name = "Pipe Bolt-Action", .level = 7, .count = 1 } } };
        std::shared_ptr<areas::developer::lists::ListsView> view;

        LeveledListsSetup()
        {
            test_texts::loadEnglish();
            areas::developer::lists::registerListActions(registry);
            view = std::make_shared<areas::developer::lists::ListsView>(areas::developer::lists::ListsHost{ .index =
                                                                                                                [this] {
                                                                                                                    return &index;
                                                                                                                },
                .open =
                    [](std::uint32_t) {
                    } });
            addSpawned(panel, tracker);
            panel.setAreas({ { .id = "world", .pages = { { .id = "time" } } },
                { .id = "developer", .pages = { { .id = "console" }, { .id = "checkpoints" }, { .id = "lists", .view = view }, { .id = "debugViews" }, { .id = "damage" } } } });
            panel.openPage(1, 2);
            test_panel::drawFrames(panel, 3);
        }
    };
}

TEST_CASE("Panel render: Developer » Leveled lists, the ray on a list", "[.render]")
{
    LeveledListsSetup setup;
    test_panel::pointAt(setup.panel, "row", "Fallout4.esm:0x2D5A1");
    WARN("Saved " << test_render::saveRender("developer-lists"));
}

TEST_CASE("Panel render: Developer » Conditions, the ray on a perk, and the perk's page", "[.render]")
{
    using namespace areas::conditions;
    using f4cf::game::ConditionLine;
    using f4cf::game::ConditionNeed;
    using f4cf::game::ConditionResult;
    using Kind = f4cf::game::ConditionValue::Kind;
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const auto perk = [](const std::uint32_t formId, std::string name, const int value) {
        return player::PerkRecord{ .formId = formId, .plugin = "Fallout4.esm", .localId = formId, .name = std::move(name), .playable = true, .special = 0, .specialValue = value };
    };
    const player::PerkChart chart{ { perk(0x0001DAFE, "Iron Fist", 1), perk(0x0004A0B5, "Big Leagues", 2), perk(0x0004B254, "Armorer", 3) } };
    const auto view = std::make_shared<ConditionsView>(
        ConditionsHost{ .active =
                            [] {
                                return std::vector<NamedOwner>{ { .owner = { .kind = OwnerKind::Package, .formId = 1 }, .name = "PlayerDefaultPackage" },
                                    { .owner = { .kind = OwnerKind::Effect, .formId = 2 }, .name = "Fortify Strength", .detail = "Raider Leather Set" },
                                    { .owner = { .kind = OwnerKind::Effect, .formId = 3 }, .name = "Rad Resistance", .detail = "Mysterious Serum" } };
                            },
            .chart =
                [&chart] {
                    return &chart;
                },
            .read =
                [](const Owner& owner) {
                    return std::optional(OwnerConditions{ .result = owner.formId == 3 || owner.formId == 0x0001DAFE ? ConditionResult::False : ConditionResult::True });
                },
            .open =
                [](const Owner&, const std::string&) {
                } });
    addSpawned(panel, tracker);
    panel.setAreas({ { .id = "world", .pages = { { .id = "time" } } },
        { .id = "developer", .pages = { { .id = "console" }, { .id = "globals" }, { .id = "settings" }, { .id = "conditions", .view = view }, { .id = "debugViews" } } } });
    panel.openPage(1, 3);
    test_panel::drawFrames(panel, 3);
    test_panel::pointAt(panel, "row", "perk:0001DAFE:0");
    WARN("Saved " << test_render::saveRender("developer-conditions"));

    const auto line = [](std::string function, std::vector<f4cf::game::ConditionValue> parameters, std::string_view comparison, const int value, const bool orNext = false) {
        return ConditionLine{ .function = std::move(function), .parameters = std::move(parameters), .comparison = comparison, .value = { .whole = value }, .orNext = orNext };
    };
    const auto strength = line("GetBaseActorValue", { { .kind = Kind::Form, .text = "Strength" } }, ">=", 1);
    auto alias = line("GetIsAliasRef", { { .whole = 4 } }, "==", 1);
    alias.subject = f4cf::game::ConditionSubject::QuestAlias;
    const OwnerConditions fist{ .name = "Iron Fist",
        .plugin = "Fallout4.esm",
        .formId = 0x0001DAFE,
        .groups = { { .id = "perkRank", .part = "1", .conditions = { .lines = { strength }, .checks = { { .result = ConditionResult::True } } } },
            { .id = "perkRank",
                .part = "2",
                .conditions = { .lines = { strength,
                                    line("HasPerk", { { .kind = Kind::Form, .text = "Iron Fist" } }, "==", 1),
                                    line("GetStageDone", { { .kind = Kind::Form, .text = "MQ101" }, { .whole = 100 } }, "==", 1, true),
                                    alias },
                    .checks = { { .result = ConditionResult::True },
                        { .result = ConditionResult::True },
                        { .result = ConditionResult::True },
                        { .needs = ConditionNeed::QuestAlias } } },
                .level = 9,
                .levelReached = false },
            { .id = "entryPoint",
                .part = "Rank 1, Mod Attack Damage: Perk Owner",
                .conditions = { .lines = { line("HasPerk", { { .kind = Kind::Form, .text = "Iron Fist" } }, "==", 0) }, .checks = { { .result = ConditionResult::True } } } },
            { .id = "entryPointOther",
                .part = "Rank 1, Mod Attack Damage: Weapon",
                .conditions = { .lines = { line("HasKeyword", { { .kind = Kind::Form, .text = "WeaponTypeUnarmed" } }, "==", 1) },
                    .checks = { { .needs = ConditionNeed::EntryPoint } },
                    .result = ConditionResult::NotEvaluated } } } };
    panel.openChild(std::make_shared<ConditionsPageView>(
                        [&fist](const Owner&) {
                            return std::optional(fist);
                        },
                        Owner{ .kind = OwnerKind::Perk, .formId = 0x0001DAFE }),
        "Iron Fist");
    test_panel::drawFrames(panel, 3);
    test_panel::pointAt(panel, "row", "list:1:3");
    WARN("Saved " << test_render::saveRender("developer-conditions-page"));

    for (auto* window : GImGui->Windows) {
        if (std::string_view(window->Name).find("Content") != std::string_view::npos) {
            ImGui::SetScrollY(window, window->ScrollMax.y);
        }
    }
    test_panel::drawFrames(panel, 2);
    test_panel::pointAt(panel, "row", "list:3:0");
    WARN("Saved " << test_render::saveRender("developer-conditions-page-entry-points"));
}

TEST_CASE("Panel render: World » Objects, the ray on a workbench", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    areas::world::registerObjectActions(registry);
    const auto object = [](const std::uint32_t formId, const std::size_t plugin, std::string editorId, std::string name) {
        return world::WorldObject{ .formId = formId,
            .plugin = plugin,
            .localId = formId & 0xFFFFFF,
            .editorId = std::move(editorId),
            .name = std::move(name),
            .type = world::ObjectType::Furniture };
    };
    const world::ObjectIndex index{ { "Fallout4.esm", "BetterBenches.esp" },
        { object(0x0012ACB3, 0, "WorkbenchArmorA", "Armor Workbench"),
            object(0x0012ACB4, 0, "WorkbenchChemlab", "Chemistry Station"),
            object(0x07000801, 1, "BB_WorkbenchSmallA", "Small Workbench"),
            object(0x000A7D21, 0, "NpcChairFederalistKitchenSit01", "Chair"),
            object(0x000A7D22, 0, "NpcBenchSubwaySit01", "Bench"),
            object(0x000A7D23, 0, "NpcBedGroundSleepingBag01", "Sleeping Bag"),
            object(0x000A7D24, 0, "AnimWallLeanMarkerA", "") } };
    const auto view = std::make_shared<areas::world::ObjectsView>(areas::world::ObjectsHost{ .index = [&index] {
        return &index;
    } });
    panel.setAreas({ { .id = "world", .pages = { { .id = "time" }, { .id = "weather" }, { .id = "objects", .view = view }, { .id = "quests" }, { .id = "toggles" } } } });
    panel.openPage(0, 2);
    test_panel::drawFrames(panel, 3);
    test_panel::pointAt(panel, "row", "BetterBenches.esp:0x801");
    WARN("Saved " << test_render::saveRender("world-objects"));
}

TEST_CASE("Panel render: a leveled list's page, the ray on what a script added, a list and an item", "[.render]")
{
    LeveledListsSetup setup;
    setup.panel.openChild(std::make_shared<areas::developer::lists::ListPageView>(areas::developer::lists::ListPageHost{ .facts =
                                                                                                                             [&](std::uint32_t) {
                                                                                                                                 return std::optional(setup.facts);
                                                                                                                             },
                                                                                      .open =
                                                                                          [](std::uint32_t) {
                                                                                          },
                                                                                      .run =
                                                                                          [](const std::string&, const actions::ParamValues&, ui::RowResultHandler) {
                                                                                          } },
                              setup.facts.formId),
        setup.facts.editorId);
    test_panel::drawFrames(setup.panel, 3);
    test_panel::pointAt(setup.panel, "row", "list:3");
    WARN("Saved " << test_render::saveRender("developer-list-page"));

    // the lists folded, the lines of the items are in sight
    test_panel::pressTarget(setup.panel, "row", "section:lists");
    test_panel::drawFrames(setup.panel, 2);
    test_panel::pointAt(setup.panel, "row", "entry:4");
    WARN("Saved " << test_render::saveRender("developer-list-page-items"));
}

namespace
{
    /**
     * Developer » Globals and Game settings as the design's previews have them: globals of three plugins, three of them
     * changed, and game settings of each kind, with an INI setting and preferences.
     */
    struct SettingsSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        records::RecordIndex globals{ { "Fallout4.esm", "DLCCoast.esm", "SettlementToggles.esp" },
            { { .formId = 0x3A, .plugin = 0, .localId = 0x3A, .editorId = "TimeScale" },
                { .formId = 0x16556E, .plugin = 0, .localId = 0x16556E, .editorId = "ChanceLegendary" },
                { .formId = 0x1D2B7A, .plugin = 0, .localId = 0x1D2B7A, .editorId = "HC_Rule_NoFastTravel" },
                { .formId = 0x0F1CA3, .plugin = 0, .localId = 0xF1CA3, .editorId = "MinRadiationToDrink" },
                { .formId = 0x0300A1B2, .plugin = 1, .localId = 0xA1B2, .editorId = "DLC03_FogIntensity" },
                { .formId = 0x07000801, .plugin = 2, .localId = 0x801, .editorId = "ST_AttacksOff" },
                { .formId = 0x07000802, .plugin = 2, .localId = 0x802, .editorId = "ST_Version", .constant = true } } };
        std::map<std::string, float> globalValues{ { "TimeScale", 5.0f },
            { "ChanceLegendary", 100.0f },
            { "HC_Rule_NoFastTravel", 1.0f },
            { "MinRadiationToDrink", 0.0f },
            { "DLC03_FogIntensity", 0.35f },
            { "ST_AttacksOff", 1.0f },
            { "ST_Version", 1.4f } };
        std::map<std::string, float> globalStarts{ { "TimeScale", 20.0f }, { "ChanceLegendary", 5.0f }, { "ST_AttacksOff", 0.0f } };
        settings::SettingIndex index{ { { .name = "fJumpHeightMin" },
            { .name = "fSneakNoticeMin" },
            { .name = "iMaxCompanionCount", .kind = settings::SettingKind::Whole },
            { .name = "bAllowHavokGrabTheLiving", .kind = settings::SettingKind::Switch },
            { .name = "sWorkshopNoPower", .kind = settings::SettingKind::Text },
            { .name = "rHUDWarning", .kind = settings::SettingKind::Color },
            { .name = "uGridsToLoad:General", .source = settings::SettingSource::Ini, .kind = settings::SettingKind::Whole },
            { .name = "sLocalSavePath:General", .source = settings::SettingSource::Ini, .kind = settings::SettingKind::Text },
            { .name = "bSaveOnPause:SaveGame", .source = settings::SettingSource::Preference, .kind = settings::SettingKind::Switch } } };
        std::map<std::string, settings::SettingValue> values{ { "fJumpHeightMin", 300.0f },
            { "fSneakNoticeMin", 0.75f },
            { "iMaxCompanionCount", std::int32_t{ 1 } },
            { "bAllowHavokGrabTheLiving", false },
            { "sWorkshopNoPower", std::string("Not enough power for this object") },
            { "rHUDWarning", std::string("255, 128, 0") },
            { "uGridsToLoad:General", std::uint32_t{ 5 } },
            { "sLocalSavePath:General", std::string("Saves\\") },
            { "bSaveOnPause:SaveGame", true } };
        std::shared_ptr<areas::ValuesView> globalsView;
        std::shared_ptr<areas::developer::settings::SettingsView> settingsView;

        SettingsSetup()
        {
            test_texts::loadEnglish();
            const auto run = [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler&) {
            };
            globalsView = std::make_shared<areas::ValuesView>(areas::developer::settings::globalsPage(),
                areas::ValuesHost{ .index =
                                       [this] {
                                           return &globals;
                                       },
                    .value =
                        [this](const records::ListedRecord& global) {
                            return globalValues.at(global.editorId);
                        },
                    .start =
                        [this](const records::ListedRecord& global) {
                            const auto found = globalStarts.find(global.editorId);
                            return found == globalStarts.end() ? std::nullopt : std::optional(found->second);
                        },
                    .help = areas::developer::settings::globalHelp,
                    .run = run });
            settingsView = std::make_shared<areas::developer::settings::SettingsView>(areas::developer::settings::SettingsHost{ .index =
                                                                                                                                    [this] {
                                                                                                                                        return &index;
                                                                                                                                    },
                .value =
                    [this](const settings::Setting& setting) {
                        return values.at(setting.name);
                    },
                .start =
                    [](const settings::Setting& setting) {
                        return setting.name == "fJumpHeightMin" ? std::optional<settings::SettingValue>(90.0f) : std::nullopt;
                    },
                .run = run });
            panel.setAreas({ { .id = "world", .pages = { { .id = "time" } } },
                { .id = "developer",
                    .pages = { { .id = "console" },
                        { .id = "checkpoints" },
                        { .id = "lists" },
                        { .id = "globals", .view = globalsView },
                        { .id = "settings", .view = settingsView },
                        { .id = "debugViews" },
                        { .id = "damage" } } } });
            panel.openPage(1, 3);
            test_panel::drawFrames(panel, 3);
        }
    };
}

TEST_CASE("Panel render: Developer » Globals, the ray on a changed one, and its switches", "[.render]")
{
    SettingsSetup setup;
    test_panel::pointAt(setup.panel, "row", "Fallout4.esm:0x16556E");
    WARN("Saved " << test_render::saveRender("developer-globals"));

    setup.globalsView->setShown(areas::ValuesShown::Switches);
    test_panel::drawFrames(setup.panel, 2);
    test_panel::pointAt(setup.panel, "reset", "SettlementToggles.esp:0x801");
    WARN("Saved " << test_render::saveRender("developer-globals-switches"));
}

TEST_CASE("Panel render: Player » Actor values, the ray on a changed one", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const std::vector<std::pair<std::string, float>> values{ { "ActionPoints", 105.0f },
        { "Agility", 10.0f },
        { "AttackDamageMult", 1.0f },
        { "CarryWeight", 260.0f },
        { "Charisma", 4.0f },
        { "CritChance", 0.0f },
        { "DamageResist", 35.0f },
        { "HC_Fatigue", 12.5f } };
    std::vector<records::ListedRecord> listed;
    for (std::size_t place = 0; place < values.size(); ++place) {
        const auto id = static_cast<std::uint32_t>(0x2C0 + place);
        listed.push_back({ .formId = id, .localId = id, .editorId = values[place].first });
    }
    const records::RecordIndex index{ { "Fallout4.esm" }, std::move(listed) };
    const auto view = std::make_shared<areas::ValuesView>(areas::actor_values::actorValuesPage({}),
        areas::ValuesHost{ .index =
                               [&] {
                                   return &index;
                               },
            .value =
                [&](const records::ListedRecord& value) {
                    return std::ranges::find(values, value.editorId, &std::pair<std::string, float>::first)->second;
                },
            .start = [](const records::ListedRecord& value) -> std::optional<float> {
                return value.editorId == "Agility" ? std::optional(3.0f) : std::nullopt;
            },
            .modified =
                [](const records::ListedRecord& value) {
                    return value.editorId == "ActionPoints";
                },
            .help =
                [](const records::ListedRecord&, const std::string&) {
                    return "Agility. " + common::formatText("actorValues.row.help", "000002C7", "Fallout4.esm", "9", "10");
                } });
    panel.setAreas({ { .id = "player", .pages = { { .id = "cheats" }, { .id = "character" }, { .id = "perks" }, { .id = "actorValues", .view = view }, { .id = "reputation" } } },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(0, 3);
    test_panel::drawFrames(panel, 3);
    test_panel::pointAt(panel, "row", "Fallout4.esm:0x2C1");
    WARN("Saved " << test_render::saveRender("player-actor-values"));
}

TEST_CASE("Panel render: Developer » Game settings, the ray on a changed one", "[.render]")
{
    SettingsSetup setup;
    setup.panel.openPage(1, 4);
    test_panel::drawFrames(setup.panel, 3);
    test_panel::pointAt(setup.panel, "row", "game:fJumpHeightMin");
    WARN("Saved " << test_render::saveRender("developer-settings"));

    // the filters folded, the read-only settings are in sight
    test_panel::pressTarget(setup.panel, "row", "settings.filters");
    test_panel::drawFrames(setup.panel, 2);
    test_panel::pointAt(setup.panel, "row", "game:sWorkshopNoPower");
    WARN("Saved " << test_render::saveRender("developer-settings-folded"));
}

TEST_CASE("Panel render: Navigation » Cells, then By square opened", "[.render]")
{
    test_panel::PanelContext context;
    test_texts::loadEnglish();
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    const auto index = sample_cells::index();
    const auto view = std::make_shared<areas::navigation::CellsView>(areas::navigation::CellsHost{ .index =
                                                                                                       [&] {
                                                                                                           return &index;
                                                                                                       },
        .run =
            [](const std::string&, const actions::ParamValues&, const ui::RowResultHandler&) {
            } });
    panel.setAreas({ { .id = "navigation", .pages = { { .id = "markers" }, { .id = "bookmarks" }, { .id = "cells", .view = view }, { .id = "testCells" } } } });
    panel.openPage(0, 2);
    test_panel::drawFrames(panel, 2);
    auto at = test_panel::targetAt("row", "Fallout4.esm:0x220CB");
    REQUIRE(at);
    for (int i = 0; i < 3; ++i) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("navigation-cells"));

    view->setKind(navigation::CellKind::Exterior);
    test_panel::pressTarget(panel, "row", "section:square");
    test_panel::drawFrames(panel, 2);
    at = test_panel::targetAt("row", "cells.go");
    REQUIRE(at);
    for (int i = 0; i < 3; ++i) {
        test_panel::drawFrame(panel, *at);
    }
    WARN("Saved " << test_render::saveRender("navigation-cells-square"));
}

TEST_CASE("Panel render: Developer » What changed, a stage that gave an item and set a global", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    using areas::developer::changes::ChangeLine;
    using enum cheats_tools::changes::ChangeSection;
    const std::optional<std::vector<ChangeLine>> lines(std::vector<ChangeLine>{ { .section = You, .name = "Perk Lone Wanderer", .before = "No", .now = "Yes" },
        { .section = Items, .name = "10mm Round", .before = "24", .now = "72" },
        { .section = Items, .name = "Stimpak", .before = "0", .now = "2", .help = "How many you carry. Form ID 00023736 of Fallout4.esm. It was 0, and is 2 now." },
        { .section = Quests, .name = "When Freedom Calls", .before = "Running, stage 10", .now = "Running, stage 40" },
        { .section = Quests, .name = "When Freedom Calls, objective 20", .before = "Not shown", .now = "Shown" },
        { .section = Globals, .name = "MinRadiantOwnedSettlements", .before = "0", .now = "1" },
        { .section = ByItself, .name = "GameHour", .before = "13.75", .now = "13.81" } });
    const auto view = std::make_shared<areas::developer::changes::ChangesView>(areas::developer::changes::ChangesHost{ .markedAt =
                                                                                                                           [] {
                                                                                                                               return std::string("at 13:45");
                                                                                                                           },
        .lines = [&]() -> const auto& {
            return lines;
        },
        .revision =
            [] {
                return 1u;
            } });
    panel.setAreas({ { .id = "target", .pages = { { .id = "nearby" } } },
        { .id = "developer", .pages = { { .id = "console" }, { .id = "checkpoints" }, { .id = "damage" }, { .id = "events" }, { .id = "changes", .view = view } } } });
    panel.openPage(1, 4);
    test_panel::drawFrames(panel, 3);
    WARN("Saved " << test_render::saveRender("developer-changes"));
}

TEST_CASE("Panel render: Target » Animations, one of them playing, and Developer » Sounds with its choice of where", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    const records::RecordIndex idles{ { "Fallout4.esm" },
        { { .formId = 0x00018BE7, .localId = 0x18BE7, .editorId = "IdleBarkeepWipeBar" },
            { .formId = 0x000A1F54, .localId = 0xA1F54, .editorId = "IdleSaluteBoS" },
            { .formId = 0x0004A1B2, .localId = 0x4A1B2, .editorId = "LooseHandgripRoot" } } };
    const auto view = std::make_shared<areas::playback::PlaybackView>(areas::target::idlesPage(),
        areas::playback::PlaybackHost{ .index =
                                           [&] {
                                               return &idles;
                                           },
            .playing =
                [] {
                    return 0x000A1F54u;
                },
            .whyNotStop =
                [] {
                    return std::string();
                },
            .whyNot =
                [](bool) {
                    return std::string();
                },
            .help =
                [](const records::ListedRecord& listed, const std::string& plugin) {
                    return common::formatText("idles.row", std::format("{:08X}", listed.formId), plugin, "Animations\\Salute.hkx");
                },
            .hasConditions =
                [](const records::ListedRecord& listed) {
                    return listed.editorId.starts_with("L");
                } });
    panel.setAreas({ { .id = "actors", .pages = { { .id = "spawn" } } },
        { .id = "target", .pages = targetPages("animations", view) },
        { .id = "developer", .pages = { { .id = "console" } } } });
    panel.openPage(1, 6);
    test_panel::drawFrames(panel, 3);
    test_panel::pointAt(panel, "row", "Fallout4.esm:0xA1F54");
    WARN("Saved " << test_render::saveRender("target-animations"));

    const records::RecordIndex sounds{ { "Fallout4.esm", "NAC.esp" },
        { { .formId = 0x0002E7B4, .localId = 0x2E7B4, .editorId = "AMBRadioStaticLP" },
            { .formId = 0x000F9A1C, .localId = 0xF9A1C, .editorId = "UIPipBoyOK" },
            { .formId = 0x1F001234, .plugin = 1, .localId = 0x1234, .editorId = "NAC_SirenLP" } } };
    const auto soundsView = std::make_shared<areas::playback::PlaybackView>(areas::developer::sounds::soundsPage(),
        areas::playback::PlaybackHost{ .index =
                                           [&] {
                                               return &sounds;
                                           },
            .playing =
                [] {
                    return 0u;
                },
            .whyNotStop =
                [] {
                    return common::text("sounds.nothingPlays");
                },
            .whyNot =
                [](bool) {
                    return std::string();
                },
            .help =
                [](const records::ListedRecord& listed, const std::string& plugin) {
                    return common::formatText("sounds.row.loop", std::format("{:08X}", listed.formId), plugin);
                } });
    panel.setAreas({ { .id = "target", .pages = { { .id = "nearby" } } },
        { .id = "developer", .pages = { { .id = "console" }, { .id = "events" }, { .id = "changes" }, { .id = "sounds", .view = soundsView } } } });
    panel.openPage(1, 3);
    test_panel::drawFrames(panel, 3);
    test_panel::pointAt(panel, "row", "Fallout4.esm:0x2E7B4");
    WARN("Saved " << test_render::saveRender("developer-sounds"));
}

TEST_CASE("Panel render: Developer » Events, watched in Concord, the choices folded and open", "[.render]")
{
    test_panel::PanelContext context;
    actions::ActionRegistry registry;
    actions::SessionTracker tracker{ registry };
    ui::ToolPanel panel{ registry, tracker };
    test_texts::loadEnglish();
    using enum events::GameEventKind;
    events::EventLog log;
    const auto add = [&](const events::GameEventKind kind, const char* about, const char* detail) {
        log.add({ .kind = kind }, about, detail);
    };
    add(CellAttach, "Museum of Freedom 0001D7F5", "about to attach");
    add(CellAttach, "Museum of Freedom 0001D7F5", "attached");
    add(CellLoaded, "Museum of Freedom 0001D7F5", "");
    add(Location, "You", "Museum of Freedom 00023768 · from Concord 0001D8CD");
    add(QuestStage, "When Freedom Calls 0001ED86", "stage 40");
    add(Menu, "PipboyMenu", "opened");
    add(Menu, "PipboyMenu", "closed");
    add(Equip, "You", "equips · 10mm Pistol 00004822");
    add(Activate, "Door 00077D22", "by You");
    add(OpenClose, "Door 00077D22", "opened · by You");
    add(Combat, "Raider 0001D808", "fights · You");
    for (int shot = 0; shot < 3; ++shot) {
        add(Hit, "Raider 0001D808", "18 damage · by You · 10mm Pistol 00004822");
    }
    add(Death, "Raider 0001D808", "dead · by You");
    add(ItemMoved, "You", "12 × .38 Round 0004CE87 · from Raider 0001D808");
    const auto view = std::make_shared<areas::developer::events::EventsView>(areas::developer::events::EventsHost{ .on =
                                                                                                                       [] {
                                                                                                                           return true;
                                                                                                                       },
        .watches =
            [](const events::EventGroup group) {
                return group != events::EventGroup::Ai && group != events::EventGroup::Effects;
            },
        .setWatches =
            [](events::EventGroup, bool) {
            },
        .targetOnly =
            [] {
                return false;
            },
        .setTargetOnly =
            [](bool) {
            },
        .lines = [&]() -> const auto& {
            return log.lines();
        },
        .timeText =
            [](const events::EventLine& line) {
                return std::format("21:26:{:02}.{}", 30 + line.number, line.number * 7 % 10);
            },
        .lineHelp =
            [](const events::EventLine& line) {
                return "21:26:44.813 · " + line.about + " · " + line.detail;
            },
        .clear =
            [] {
            } });
    panel.setAreas({ { .id = "target", .pages = { { .id = "nearby" } } },
        { .id = "developer",
            .pages = { { .id = "console" },
                { .id = "checkpoints" },
                { .id = "lists" },
                { .id = "globals" },
                { .id = "settings" },
                { .id = "conditions" },
                { .id = "debugViews" },
                { .id = "damage" },
                { .id = "events", .view = view } } } });
    panel.openPage(1, 8);
    test_panel::drawFrames(panel, 3);
    test_panel::pointAt(panel, "row", areas::developer::events::WATCH);
    WARN("Saved " << test_render::saveRender("events"));

    test_panel::pressTarget(panel, "row", "section:events");
    test_panel::drawFrames(panel, 2);
    test_panel::pointAt(panel, "row", "events.group.cells");
    WARN("Saved " << test_render::saveRender("events-choices"));
}
