#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <set>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/navigation/BookmarksView.h"
#include "areas/navigation/NavigationActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::navigation::BookmarksView;
using navigation::Bookmark;
using navigation::BookmarkPlace;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";
    constexpr std::string_view BUTTON = "button";

    /**
     * The panel with Navigation » Bookmarks only, over a file kept in memory, which the registry's bookmark actions
     * change as the mod's do, and a load order with the plugins given.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::set<std::string> plugins{ "Fallout4.esm" };
        std::vector<Bookmark> file{
            { .name = "Corvega roof", .plugin = "Fallout4.esm", .localId = 0x3C, .place = "Corvega Assembly Plant", .heading = 90.0f, .saved = "2026-11-20T09:41:00" },
            { .name = "Nuka-Town market", .plugin = "DLCNukaWorld.esm", .localId = 0x2B4D, .place = "Nuka-Town USA", .saved = "2026-11-28T10:00:00" },
            { .name = "Lighting test", .plugin = "Fallout4.esm", .localId = 0x3C, .place = "Sanctuary Hills", .saved = "2026-11-25T18:30:00" }
        };
        std::vector<std::string> gone;
        std::shared_ptr<BookmarksView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            registry.add({ .id = areas::navigation::BOOKMARK,
                .actionClass = actions::ActionClass::Persistent,
                .params = { { .name = "name", .type = actions::ParamType::String, .defaultValue = actions::Value(std::string()) } },
                .run = [this](const actions::Params& params) {
                    const auto given = params.getString("name");
                    const auto name = navigation::uniqueBookmarkName(file, given.empty() ? "Here 12:00" : given);
                    file.push_back({ .name = name, .plugin = "Fallout4.esm", .localId = 0x3C, .place = "Here", .saved = "2026-11-30T12:00:00" });
                    return actions::ActionResult::done("Bookmarked.");
                } });
            registry.add({ .id = areas::navigation::GO_BOOKMARK,
                .actionClass = actions::ActionClass::Persistent,
                .params = { { .name = "name", .type = actions::ParamType::String } },
                .run = [this](const actions::Params& params) {
                    gone.push_back(params.getString("name"));
                    return actions::ActionResult::done("Going.");
                } });
            registry.add({ .id = areas::navigation::GO_POINTED, .actionClass = actions::ActionClass::Persistent, .run = [this](const actions::Params&) {
                              gone.emplace_back("pointed");
                              return actions::ActionResult::done("Going.");
                          } });
            registry.add({ .id = areas::navigation::REMOVE_BOOKMARK,
                .actionClass = actions::ActionClass::Persistent,
                .params = { { .name = "name", .type = actions::ParamType::String } },
                .run = [this](const actions::Params& params) {
                    std::erase_if(file, [&](const Bookmark& bookmark) {
                        return bookmark.name == params.getString("name");
                    });
                    return actions::ActionResult::done("Removed.");
                } });
            view = std::make_shared<BookmarksView>(areas::navigation::BookmarksHost{ .read =
                                                                                         [this] {
                                                                                             return navigation::BookmarksRead{ .bookmarks = file };
                                                                                         },
                .place =
                    [this](const Bookmark& bookmark) {
                        return plugins.contains(bookmark.plugin) ? BookmarkPlace::Available : BookmarkPlace::PluginMissing;
                    },
                .run =
                    [this](const std::string& id, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                        panel.runRow(id, params, std::move(onResult));
                    } });
            panel.setAreas({ { .id = "navigation", .pages = { { .id = "bookmarks", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        /**
         * A press in the middle of a row's Go button, in the value's place before the slot.
         */
        void pressGo(const std::string_view key)
        {
            for (const auto& target : controls::targets().targets()) {
                if (target.kind == ROW && target.key == key) {
                    const controls::SliderLayout layout;
                    const ImVec2 at(target.rect.Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, target.rect.GetCenter().y);
                    for (const bool pressed : { false, false, true, false, false }) {
                        test_panel::drawFrame(panel, at, pressed);
                    }
                    return;
                }
            }
            FAIL("no row " << key);
        }

        /**
         * The names of the bookmarks the list shows, in its order.
         */
        std::vector<std::string> shownNames() const
        {
            std::vector<std::string> names;
            for (const auto place : view->shownBookmarks()) {
                names.push_back(view->bookmarks()[place].name);
            }
            return names;
        }
    };
}

TEST_CASE("BookmarksView: the bookmarks newest first, each a row with Remove and Go, under Bookmark here")
{
    TestSetup setup;

    CHECK(setup.shownNames() == std::vector<std::string>{ "Nuka-Town market", "Lighting test", "Corvega roof" });
    CHECK(targetAt(ROW, "bookmarks.here"));
    CHECK(targetAt(BUTTON, "bookmarks.here/Save"));
    CHECK(targetAt(ROW, "bookmark:Corvega roof"));
    CHECK(targetAt(BUTTON, "bookmark:Corvega roof/Remove"));
}

TEST_CASE("BookmarksView: Save with no name makes a bookmark, which the list shows first")
{
    TestSetup setup;

    pressTarget(setup.panel, BUTTON, "bookmarks.here/Save");
    drawFrames(setup.panel, 2);

    REQUIRE(setup.file.size() == 4);
    CHECK(setup.shownNames().front() == "Here 12:00");
}

TEST_CASE("BookmarksView: Go runs with the bookmark's name, and Remove takes it out of the list")
{
    TestSetup setup;

    setup.pressGo("bookmark:Corvega roof");
    CHECK(setup.gone == std::vector<std::string>{ "Corvega roof" });

    pressTarget(setup.panel, BUTTON, "bookmark:Corvega roof/Remove");
    drawFrames(setup.panel, 2);
    CHECK(setup.file.size() == 2);
    CHECK_FALSE(targetAt(ROW, "bookmark:Corvega roof"));
}

TEST_CASE("BookmarksView: a bookmark whose plugin is not loaded runs no Go, says which plugin, and is still removed")
{
    TestSetup setup;

    setup.pressGo("bookmark:Nuka-Town market");
    CHECK(setup.gone.empty());

    pointAt(setup.panel, ROW, "bookmark:Nuka-Town market");
    CHECK(setup.panel.helpLine().text().find("Not available: DLCNukaWorld.esm is not loaded.") != std::string::npos);

    pressTarget(setup.panel, BUTTON, "bookmark:Nuka-Town market/Remove");
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Lighting test", "Corvega roof" });
}

TEST_CASE("BookmarksView: the help line says the place, the facing and when it was saved")
{
    TestSetup setup;

    pointAt(setup.panel, ROW, "bookmark:Corvega roof");
    const auto help = setup.panel.helpLine().text();
    CHECK(help.find("Corvega Assembly Plant, facing east; saved 20 November") != std::string::npos);
    CHECK(help.find("09:41") != std::string::npos);
}

TEST_CASE("BookmarksView: the search shows the bookmarks it finds by name")
{
    TestSetup setup;

    setup.panel.setSearchQuery("corvega");
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Corvega roof" });

    setup.panel.setSearchQuery("");
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames().size() == 3);
}

TEST_CASE("BookmarksView: Go where I point stands under Bookmark here and runs its action")
{
    TestSetup setup;

    setup.pressGo(areas::navigation::GO_POINTED);
    CHECK(setup.gone == std::vector<std::string>{ "pointed" });
}
