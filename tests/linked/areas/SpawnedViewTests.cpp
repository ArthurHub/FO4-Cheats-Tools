#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/actors/SpawnedView.h"
#include "core/common/Texts.h"
#include "ui/ToolPanel.h"

using namespace cheats_tools;
using areas::actors::SpawnedView;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";

    /**
     * The panel at its front page with the Actors area's Spawned this session over the tracker's spawns, the spawn
     * removal registered as the actor actions have it, and three spawns: five foe raiders of which three are left, one
     * allied settler, and a power armor frame.
     */
    struct SpawnSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::vector<int> removed;
        bool frameWorn = false;

        SpawnSetup()
        {
            test_texts::loadEnglish();
            panel.setAreas({ { .id = "developer", .pages = { { .id = "console" } } } });
            registry.add({ .id = actors::REMOVE_SPAWN_ACTION,
                .actionClass = actions::ActionClass::Persistent,
                .params = { { .name = "spawn", .type = actions::ParamType::Int } },
                .run = [this](const actions::Params& params) {
                    removed.push_back(params.getInt("spawn"));
                    tracker.spawns().remove(params.getInt("spawn"));
                    return actions::ActionResult::done("Removed.");
                } });
            tracker.spawns().add({ .record = 0x100,
                .name = "Raider",
                .plugin = "Fallout4.esm",
                .localId = 0x100,
                .count = 5,
                .disposition = actors::Disposition::Foe,
                .when = "14:56",
                .where = "Sanctuary Hills",
                .references = { 0xFF000001, 0xFF000002, 0xFF000003 } });
            tracker.spawns().add({ .record = 0x200,
                .name = "Settler",
                .plugin = "Fallout4.esm",
                .localId = 0x200,
                .count = 1,
                .disposition = actors::Disposition::Ally,
                .when = "15:02",
                .references = { 0xFF000004 } });
            tracker.spawns().add({ .kind = actors::SpawnKind::PowerArmor,
                .record = 0x19DED9,
                .name = "T-60 power armor",
                .plugin = "Fallout4.esm",
                .localId = 0x19DED9,
                .count = 1,
                .when = "15:10",
                .where = "Sanctuary Hills",
                .references = { 0xFF000005 } });
            panel.addFrontPageView(std::make_shared<SpawnedView>(areas::actors::SpawnedHost{ .spawns = [this]() -> const std::vector<actors::Spawn>& {
                                                                                                return tracker.spawns().spawns();
                                                                                            },
                .states =
                    [this](const actors::Spawn& spawn) {
                        return actors::SpawnStates{ .dead = spawn.number == 1 ? 1 : 0,
                            .inCombat = spawn.number == 1 ? 2 : 0,
                            .nearestMeters = 12.4f,
                            .worn = spawn.number == 3 && frameWorn };
                    },
                .run =
                    [this](const std::string& id, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                        panel.runRow(id, params, std::move(onResult));
                    } }));
            drawFrames(panel, 2);
        }
    };
}

TEST_CASE("SpawnedView: the front page lists each spawn, how many are left of how many and as what")
{
    SpawnSetup setup;

    CHECK(targetAt(ROW, "frontPage.spawn.1"));
    CHECK(targetAt(ROW, "frontPage.spawn.2"));
    CHECK_FALSE(targetAt(ROW, actors::REMOVE_SPAWNED_ACTION));

    pointAt(setup.panel, ROW, "frontPage.spawn.1");
    const auto raiders = setup.panel.helpLine().text();
    CHECK(raiders.find("Raider · 3 of 5 · as foes") != std::string::npos);
    CHECK(raiders.find(common::formatText("frontPage.spawnWhenWhere", "14:56", "Sanctuary Hills")) != std::string::npos);
    CHECK(raiders.find("1 dead, 2 in combat.") != std::string::npos);
    CHECK(raiders.find(common::formatText("frontPage.spawnNearest", 12)) != std::string::npos);

    pointAt(setup.panel, ROW, "frontPage.spawn.2");
    const auto settler = setup.panel.helpLine().text();
    CHECK(settler.find("Settler · 1 · as an ally") != std::string::npos);
    CHECK(settler.find(common::formatText("frontPage.spawnWhen", "15:02")) != std::string::npos);
    CHECK(settler.find("dead") == std::string::npos);
}

TEST_CASE("SpawnedView: a power armor frame placed is a row named by its set, its help line where it is or that you are in it")
{
    SpawnSetup setup;

    CHECK(targetAt(ROW, "frontPage.spawn.3"));
    pointAt(setup.panel, ROW, "frontPage.spawn.3");
    auto frame = setup.panel.helpLine().text();
    CHECK(frame.find("T-60 power armor") != std::string::npos);
    CHECK(frame.find(" · ") == std::string::npos);
    CHECK(frame.find(common::formatText("frontPage.placedWhenWhere", "15:10", "Sanctuary Hills")) != std::string::npos);
    CHECK(frame.find(common::formatText("frontPage.spawnDistance", 12)) != std::string::npos);
    CHECK(frame.find(common::text("frontPage.frameRemoveHelp")) != std::string::npos);

    setup.frameWorn = true;
    pointAt(setup.panel, ROW, "frontPage.spawn.3");
    frame = setup.panel.helpLine().text();
    CHECK(frame.find(common::text("frontPage.spawnWorn")) != std::string::npos);
    CHECK(frame.find(common::formatText("frontPage.spawnDistance", 12)) == std::string::npos);
}

TEST_CASE("SpawnedView: a spawn's Remove removes that spawn only, through the panel's run")
{
    SpawnSetup setup;

    CHECK(pressTarget(setup.panel, ROW, "frontPage.spawn.1"));
    CHECK(setup.removed == std::vector<int>{ 1 });
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt(ROW, "frontPage.spawn.1"));
    CHECK(targetAt(ROW, "frontPage.spawn.2"));
}

TEST_CASE("SpawnedView: a spawn the tracker no longer has leaves no row")
{
    SpawnSetup setup;
    for (const int number : { 1, 2, 3 }) {
        setup.tracker.spawns().remove(number);
    }
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt(ROW, "frontPage.spawn.1"));
    CHECK_FALSE(targetAt(ROW, "frontPage.spawn.3"));
}
