#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/target/NearbyView.h"
#include "areas/target/TargetActions.h"
#include "areas/target/TargetBar.h"

using namespace cheats_tools;
using areas::target::NearbyView;
using areas::target::TargetBar;
using target::NearbyRecord;
using target::TargetFacts;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";
    constexpr std::string_view BUTTON = "button";

    /**
     * The panel with Target » Nearby and its target bar, over a raider, a rifle, a chest that is disabled and a wall. A Pick picks as the game
     * does, and Clear drops the pick; the host counts its scans.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::optional<std::vector<NearbyRecord>> around = std::vector<NearbyRecord>{
            { .formId = 0xFF001B2E, .baseId = 0x10, .recordType = "NPC_", .name = "Raider Waster", .meters = 7.0f },
            { .formId = 0x200, .baseId = 0x20, .recordType = "WEAP", .name = "Combat Rifle", .meters = 2.5f },
            { .formId = 0x300, .baseId = 0x30, .recordType = "CONT", .name = "Chest", .meters = 4.0f, .disabled = true },
            { .formId = 0x400, .baseId = 0x1F3A2, .recordType = "STAT", .meters = 1.0f },
        };
        std::optional<TargetFacts> picked;
        int scans = 0;
        bool unseenToo = false;
        std::vector<std::string> ran;
        std::shared_ptr<NearbyView> view;
        std::shared_ptr<TargetBar> bar;

        TestSetup()
        {
            test_texts::loadEnglish();
            const ui::RowRunner run = [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                ran.push_back(actionId);
                if (actionId == areas::target::POINT) {
                    return;
                }
                if (actionId == areas::target::CLEAR) {
                    picked.reset();
                    return;
                }
                const auto& reference = std::get<std::string>(params.at(areas::target::REFERENCE_PARAM));
                ran.back() += " " + reference;
                picked = TargetFacts{ .formId = static_cast<std::uint32_t>(std::stoul(reference, nullptr, 16)),
                    .baseId = 0x10,
                    .name = "Raider Waster",
                    .plugin = "Fallout4.esm",
                    .actor = true,
                    .meters = 7.0f };
                onResult(actions::ActionResult::done("Picked Raider Waster."));
            };
            bar = std::make_shared<TargetBar>(areas::target::TargetBarHost{ .target =
                                                                                [this] {
                                                                                    return picked;
                                                                                },
                .run = run });
            view = std::make_shared<NearbyView>(areas::target::NearbyHost{ .picked =
                                                                               [this] {
                                                                                   return picked ? picked->formId : 0u;
                                                                               },
                .scan =
                    [this] {
                        ++scans;
                        return around;
                    },
                .unseenToo =
                    [this] {
                        return unseenToo;
                    },
                .setUnseenToo =
                    [this](const bool on) {
                        unseenToo = on;
                    },
                .run = run });
            panel.setAreas({ { .id = "target", .pages = { { .id = "nearby", .view = view, .pinned = bar } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }
    };
}

TEST_CASE("NearbyView: the references near by kind, nearest first, without statics and disabled ones at first")
{
    TestSetup setup;

    CHECK(setup.view->shownReferences() == std::vector<std::uint32_t>{ 0xFF001B2E, 0x200 });
    CHECK(targetAt(ROW, "section:actors"));
    CHECK(targetAt(ROW, "section:items"));
    CHECK_FALSE(targetAt(BUTTON, areas::target::CLEAR));
}

TEST_CASE("NearbyView: the filters narrow the list, and one kind alone has no heading")
{
    TestSetup setup;

    setup.view->setFilter({ .kinds = debugviews::KindsFilter::DoorsAndContainers, .disabledToo = true });
    drawFrames(setup.panel, 2);

    CHECK(setup.view->shownReferences() == std::vector<std::uint32_t>{ 0x300 });
    CHECK_FALSE(targetAt(ROW, "section:doorsAndContainers"));
}

TEST_CASE("NearbyView: Pick picks the row's reference, shown in the bar, and Clear drops it")
{
    TestSetup setup;

    pressTarget(setup.panel, ROW, "FF001B2E");
    REQUIRE(setup.ran == std::vector<std::string>{ "target.pick FF001B2E" });
    drawFrames(setup.panel, 1);

    // the picked row has no Pick to press
    pressTarget(setup.panel, ROW, "FF001B2E");
    CHECK(setup.ran.size() == 1);
    pointAt(setup.panel, ROW, "FF001B2E");
    CHECK(setup.panel.helpLine().text().find("It is the target now.") != std::string::npos);

    pressTarget(setup.panel, BUTTON, areas::target::CLEAR);
    CHECK(setup.ran == std::vector<std::string>{ "target.pick FF001B2E", "target.clear" });
    drawFrames(setup.panel, 1);
    CHECK_FALSE(targetAt(BUTTON, areas::target::CLEAR));
}

TEST_CASE("TargetBar: Nearby opens the list from a page that acts on the pick, with a pick and without one")
{
    TestSetup setup;
    int opened = 0;
    const auto bar = std::make_shared<TargetBar>(areas::target::TargetBarHost{ .target =
                                                                                   [&] {
                                                                                       return setup.picked;
                                                                                   },
        .openNearby =
            [&] {
                ++opened;
            } });
    setup.panel.setAreas({ { .id = "target", .pages = { { .id = "nearby", .view = setup.view, .pinned = setup.bar }, { .id = "actions", .pinned = bar } } } });
    // Nearby's own bar has no button to itself
    CHECK_FALSE(targetAt(BUTTON, "target.nearby"));
    setup.panel.openPage(0, 1);
    drawFrames(setup.panel, 2);

    pointAt(setup.panel, BUTTON, "target.nearby");
    CHECK(setup.panel.helpLine().text().find("Nearby") != std::string::npos);
    CHECK_FALSE(targetAt(BUTTON, areas::target::CLEAR));
    pressTarget(setup.panel, BUTTON, "target.nearby");
    CHECK(opened == 1);

    setup.picked = TargetFacts{ .formId = 0x200, .baseId = 0x20, .name = "Combat Rifle" };
    drawFrames(setup.panel, 1);
    CHECK(targetAt(BUTTON, areas::target::CLEAR));
    pressTarget(setup.panel, BUTTON, "target.nearby");
    CHECK(opened == 2);
}

TEST_CASE("NearbyView: what is near is scanned again while the ray is off the list, and stands while it is on it")
{
    TestSetup setup;
    const auto wait = [&](const auto& frame) {
        for (int i = 0; i < 200; ++i) {
            frame();
        }
    };

    const int before = setup.scans;
    const auto row = targetAt(ROW, "00000200");
    REQUIRE(row);
    wait([&] {
        test_panel::drawFrame(setup.panel, *row);
    });
    CHECK(setup.scans == before);

    setup.around->erase(setup.around->begin());
    wait([&] {
        drawFrames(setup.panel, 1);
    });
    CHECK(setup.scans > before);
    CHECK(setup.view->shownReferences() == std::vector<std::uint32_t>{ 0x200 });
}

TEST_CASE("NearbyView: with no game loaded it says so, and lists what is near once one is")
{
    TestSetup setup;
    const auto around = setup.around;
    setup.around.reset();
    setup.view->shown(false);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->shownReferences().empty());
    CHECK_FALSE(targetAt(ROW, "00000200"));

    setup.around = around;
    setup.view->shown(false);
    drawFrames(setup.panel, 2);
    CHECK(targetAt(ROW, "00000200"));
}

TEST_CASE("NearbyView: the panel's search counts every kind in range, disabled ones too, and opening the page shows them")
{
    TestSetup setup;

    setup.panel.setSearchQuery("chest");
    setup.panel.openFrontPage();
    drawFrames(setup.panel, 1);
    REQUIRE(pressTarget(setup.panel, "area", "target"));
    drawFrames(setup.panel, 2);

    CHECK(setup.view->filter().disabledToo);
    CHECK(setup.view->shownReferences() == std::vector<std::uint32_t>{ 0x300 });
}

TEST_CASE("TargetBar: Point has the player point, with a pick and without one")
{
    TestSetup setup;

    pressTarget(setup.panel, BUTTON, areas::target::POINT);
    REQUIRE(setup.ran == std::vector<std::string>{ "target.point" });

    pressTarget(setup.panel, ROW, "FF001B2E");
    drawFrames(setup.panel, 1);
    pressTarget(setup.panel, BUTTON, areas::target::POINT);
    CHECK(setup.ran.back() == "target.point");
}

TEST_CASE("NearbyView: under Options, Point at the unseen too is set for Point")
{
    TestSetup setup;

    pressTarget(setup.panel, ROW, "nearby.options");
    drawFrames(setup.panel, 2);
    pressTarget(setup.panel, ROW, "nearby.unseenToo");
    CHECK(setup.unseenToo);
}
