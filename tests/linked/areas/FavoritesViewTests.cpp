#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "../TestFolder.h"
#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/favorites/FavoriteActions.h"
#include "areas/favorites/FavoritesView.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"
#include "favorites/FavoritesFile.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using actions::ActionClass;
using actions::ActionResult;
using actions::FormRef;
using actions::Params;
using actions::ParamType;
using actions::Value;
using areas::favorites::FavoritesView;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";

    const FormRef STIMPAK{ .plugin = "Fallout4.esm", .localId = 0x023736 };
    const FormRef HARPOON_GUN{ .plugin = "DLCCoast.esm", .localId = 0x0001A2B3 };

    /**
     * The panel with Favorites only, its view over the favorites' own actions and a file in the test case's temp folder, the stars
     * over the same file, an item add, a switch and a Go as the areas register theirs, and a load order of
     * Fallout4.esm only.
     */
    struct TestSetup
    {
        std::filesystem::path folder = test_folder::caseFolder("favorites-view");
        std::filesystem::path file = folder / favorites::FAVORITES_FILE;
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        ui::FavoriteStars stars{ registry, [] {
                                    return areas::favorites::favoritesStore();
                                } };
        std::vector<int> added;
        bool godMode = false;
        std::shared_ptr<FavoritesView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            std::filesystem::remove_all(folder);
            std::filesystem::create_directories(folder);
            areas::favorites::registerFavoriteActions(registry, file, favorites::ReadOn::Caller);
            registry.setFormCheck([](const FormRef& ref) {
                return ref.plugin == "Fallout4.esm" ? std::string() : common::formatText("favorites.pluginMissing", ref.plugin);
            });
            registry.add({ .id = "items.add",
                .actionClass = ActionClass::Persistent,
                .params = { { .name = "item", .type = ParamType::Form }, { .name = "count", .type = ParamType::Int, .defaultValue = Value(1) } },
                .run = [this](const Params& params) {
                    added.push_back(params.getInt("count"));
                    return ActionResult::done("Added.");
                } });
            registry.add({ .id = "player.godMode",
                .actionClass = ActionClass::Temporary,
                .params = { { .name = "on", .type = ParamType::Bool } },
                .run =
                    [this](const Params& params) {
                        godMode = params.getBool("on");
                        return ActionResult::done("Done.");
                    },
                .isOn =
                    [this] {
                        return godMode;
                    },
                .turnOff =
                    [this] {
                        godMode = false;
                        return ActionResult::done("Off.");
                    } });
            registry.add(
                { .id = "navigation.goTestCell", .actionClass = ActionClass::Persistent, .params = { { .name = "cell", .type = ParamType::String } }, .run = [](const Params&) {
                     return ActionResult::done("Going.");
                 } });
            REQUIRE(favorites::writeFavorites(file,
                { { .action = "navigation.goTestCell", .params = { { "cell", std::string("DebugRange") } }, .name = "DebugRange", .kept = "2026-11-28T10:00:00" },
                    { .action = "items.add", .params = { { "item", STIMPAK }, { "count", 25 } }, .name = "Stimpak", .kept = "2026-11-29T10:00:00" },
                    { .action = "player.godMode", .name = "God mode", .kept = "2026-11-30T10:00:00" },
                    { .action = "items.add", .params = { { "item", HARPOON_GUN }, { "count", 1 } }, .name = "Harpoon Gun", .kept = "2026-12-01T10:00:00" } })
                    .empty());
            ui::setFavoriteStars(&stars);
            view = std::make_shared<FavoritesView>(registry,
                areas::favorites::FavoritesHost{ .store =
                                                     [] {
                                                         return areas::favorites::favoritesStore();
                                                     },
                    .run =
                        [this](const std::string& id, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                            panel.runRow(id, params, std::move(onResult));
                        } });
            panel.setAreas({ { .id = "favorites", .pages = { { .id = "favorites", .view = view } }, .onePage = true }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        ~TestSetup()
        {
            ui::setFavoriteStars(nullptr);
        }

        /**
         * A press in the middle of a row's button, in the value's place before the slot.
         */
        void pressButton(const std::string_view key)
        {
            const auto at = targetAt(ROW, key);
            REQUIRE(at);
            for (const auto& target : controls::targets().targets()) {
                if (target.kind == ROW && target.key == key) {
                    const controls::SliderLayout layout;
                    const ImVec2 point(target.rect.Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, target.rect.GetCenter().y);
                    for (const bool pressed : { false, false, true, false, false }) {
                        test_panel::drawFrame(panel, point, pressed);
                    }
                    return;
                }
            }
        }

        /**
         * The actions of the favorites the file has now, in its order.
         */
        std::vector<std::string> fileNames() const
        {
            std::vector<std::string> names;
            for (const auto& favorite : favorites::readFavorites(file).favorites) {
                names.push_back(favorite.name);
            }
            return names;
        }
    };
}

TEST_CASE("FavoritesView: the favorites by the area of their action, in the area list's order, each in the order kept")
{
    TestSetup setup;

    // Items, Player, then Navigation, whatever the file's order
    const auto items = targetAt(ROW, "section:items");
    const auto player = targetAt(ROW, "section:player");
    const auto navigation = targetAt(ROW, "section:navigation");
    REQUIRE(items);
    REQUIRE(player);
    REQUIRE(navigation);
    CHECK(items->y < player->y);
    CHECK(player->y < navigation->y);
    CHECK(targetAt(ROW, FavoritesView::rowKey(1))->y < targetAt(ROW, FavoritesView::rowKey(3))->y);

    pressTarget(setup.panel, ROW, "section:items");
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt(ROW, FavoritesView::rowKey(1)));
    CHECK(targetAt(ROW, FavoritesView::rowKey(2)));
}

TEST_CASE("FavoritesView: a favorite runs its action with its kept parameters, and a switch shows and flips its state")
{
    TestSetup setup;

    setup.pressButton(FavoritesView::rowKey(1));
    CHECK(setup.added == std::vector<int>{ 25 });

    pressTarget(setup.panel, ROW, FavoritesView::rowKey(2));
    CHECK(setup.godMode);
    CHECK(setup.tracker.onActions().size() == 1);
}

TEST_CASE("FavoritesView: one whose plugin is not loaded is disabled and says which, and its star still removes it")
{
    TestSetup setup;

    setup.pressButton(FavoritesView::rowKey(3));
    CHECK(setup.added.empty());
    pointAt(setup.panel, ROW, FavoritesView::rowKey(3));
    CHECK(setup.panel.helpLine().text().find("Cannot run: DLCCoast.esm is not loaded.") != std::string::npos);

    pressTarget(setup.panel, ui::STAR_TARGET, FavoritesView::rowKey(3));
    CHECK(setup.fileNames() == std::vector<std::string>{ "DebugRange", "Stimpak", "God mode" });
}

TEST_CASE("FavoritesView: a star pressed off keeps its row until the page is left, and pressed again puts it back in its place")
{
    TestSetup setup;

    pressTarget(setup.panel, ui::STAR_TARGET, FavoritesView::rowKey(1));
    drawFrames(setup.panel, 2);
    CHECK(setup.fileNames() == std::vector<std::string>{ "DebugRange", "God mode", "Harpoon Gun" });
    CHECK(targetAt(ROW, FavoritesView::rowKey(1)));
    pointAt(setup.panel, ROW, FavoritesView::rowKey(1));
    CHECK(setup.panel.helpLine().text().find("Not a favorite now") != std::string::npos);

    pressTarget(setup.panel, ui::STAR_TARGET, FavoritesView::rowKey(1));
    CHECK(setup.fileNames() == std::vector<std::string>{ "DebugRange", "Stimpak", "God mode", "Harpoon Gun" });
    CHECK(favorites::readFavorites(setup.file).favorites[1].kept == "2026-11-29T10:00:00");

    // off again, and the page left: the row is gone as it is shown again
    pressTarget(setup.panel, ui::STAR_TARGET, FavoritesView::rowKey(1));
    setup.panel.openPage(1, 0);
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->favorites().favorites.size() == 3);
}

TEST_CASE("FavoritesView: with no favorites it lists none, and a file that is not TOML is left as it is")
{
    TestSetup setup;

    std::filesystem::remove(setup.file);
    setup.panel.openPage(1, 0);
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->favorites().favorites.empty());
    CHECK_FALSE(targetAt(ROW, "section:items"));

    {
        std::ofstream out(setup.file);
        out << "[[favorite]\n";
    }
    setup.panel.openPage(1, 0);
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);
    CHECK_FALSE(setup.view->favorites().error.empty());
}
