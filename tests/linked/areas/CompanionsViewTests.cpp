#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/actors/CompanionsView.h"
#include "areas/target/TargetActions.h"
#include "areas/target/TargetBar.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::actors::CompanionLine;
using areas::actors::CompanionList;
using areas::actors::CompanionsView;
using areas::actors::YourCompanion;
using test_panel::drawFrames;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";
    constexpr std::string_view BUTTON = "button";

    const actions::FormRef PIPER{ .plugin = "Fallout4.esm", .localId = 0x2F1F };
    const actions::FormRef CAIT{ .plugin = "Fallout4.esm", .localId = 0x79305 };
    const actions::FormRef DANSE{ .plugin = "Fallout4.esm", .localId = 0x5DE4D };

    /**
     * A companion row's key, as the view names it.
     */
    std::string rowKey(const actions::FormRef& actor)
    {
        return "companion:" + actor.plugin + ":" + std::format("{:#x}", actor.localId);
    }

    /**
     * The panel with Actors » Companions only: Piper with the player, Cait in the list, Danse dead. The host records each
     * run with its params, and a cheat turned on is held on the actor its run names.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        std::optional<YourCompanion> companion = YourCompanion{ .actor = PIPER, .name = "Piper", .affinity = "Affinity 320.", .canUnlock = true };
        CompanionList list{ .companions = { { .name = "Cait", .actor = CAIT },
                                { .name = "Piper", .actor = PIPER, .withYou = true },
                                { .name = "Paladin Danse", .actor = DANSE, .why = "This companion is dead." } },
            .notLoaded = 1 };
        std::vector<std::pair<std::string, actions::ParamValues>> runs;
        std::vector<std::string> held;
        bool onTarget = false;
        int reloads = 0;
        std::shared_ptr<CompanionsView> view;

        explicit TestSetup(const bool withCompanion = true)
        {
            test_texts::loadEnglish();
            if (!withCompanion) {
                companion.reset();
                list.companions[1].withYou = false;
            }
            view = std::make_shared<CompanionsView>(areas::actors::CompanionsHost{ .withYou =
                                                                                       [this] {
                                                                                           return companion ? companion->name : std::string("None");
                                                                                       },
                .yourCompanion =
                    [this] {
                        return companion;
                    },
                .onTarget =
                    [this] {
                        return onTarget;
                    },
                .setOnTarget =
                    [this](const bool on) {
                        onTarget = on;
                    },
                .targetBar = std::make_shared<areas::target::TargetBar>(areas::target::TargetBarHost{ .target =
                                                                                                          [] {
                                                                                                              return std::optional<target::TargetFacts>();
                                                                                                          },
                    .run =
                        [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler&) {
                            runs.emplace_back(actionId, params);
                        } }),
                .cheatOn =
                    [this](const std::string& actionId, const actions::FormRef&) {
                        return std::ranges::contains(held, actionId);
                    },
                .companions =
                    [this] {
                        return list;
                    },
                .reload =
                    [this] {
                        ++reloads;
                    },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        runs.emplace_back(actionId, params);
                        if (const auto on = params.find("on"); on != params.end() && std::get<bool>(on->second)) {
                            held.push_back(actionId);
                        }
                        onResult(actions::ActionResult::done(""));
                    } });
            panel.setAreas({ { .id = "actors", .pages = { { .id = "spawn" }, { .id = "companions", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 1);
            drawFrames(panel, 2);
        }

        /**
         * A press in the middle of a row's main button, in the value's place before the slot.
         */
        void pressMain(const std::string_view key)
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
    };
}

TEST_CASE("CompanionsView: with a companion, Your companion is open at first and the list folded; the file is read as the page is shown")
{
    TestSetup setup;

    CHECK(setup.reloads == 1);
    CHECK(targetAt(ROW, "section:yourCompanion"));
    CHECK(targetAt(ROW, areas::actors::COMPANION_INFINITE_AMMO));
    CHECK(targetAt(ROW, areas::actors::COMPANION_POWER_ARMOR_NEVER_BREAKS));
    CHECK(targetAt(ROW, "section:companions"));
    CHECK_FALSE(targetAt(ROW, rowKey(CAIT)));
}

TEST_CASE("CompanionsView: with no companion, Your companion is folded at first and the list open")
{
    TestSetup setup(false);

    CHECK_FALSE(targetAt(ROW, areas::actors::COMPANION_INFINITE_AMMO));
    CHECK(targetAt(ROW, rowKey(CAIT)));
}

TEST_CASE("CompanionsView: a cheat's switch turns it on for the companion with you, and Unlock runs Next affinity talk on them")
{
    TestSetup setup;

    pressTarget(setup.panel, ROW, areas::actors::COMPANION_INFINITE_AMMO);
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].first == areas::actors::COMPANION_INFINITE_AMMO);
    CHECK(std::get<bool>(setup.runs[0].second.at("on")));
    CHECK(std::get<actions::FormRef>(setup.runs[0].second.at("actor")) == PIPER);

    drawFrames(setup.panel, 2);
    pressTarget(setup.panel, ROW, areas::actors::COMPANION_INFINITE_AMMO);
    REQUIRE(setup.runs.size() == 2);
    CHECK_FALSE(std::get<bool>(setup.runs[1].second.at("on")));

    setup.pressMain("companion:nextAffinity");
    REQUIRE(setup.runs.size() == 3);
    CHECK(setup.runs[2].first == areas::actors::COMPANION_NEXT_AFFINITY);
    CHECK(std::get<actions::FormRef>(setup.runs[2].second.at("actor")) == PIPER);
}

TEST_CASE("CompanionsView: a companion's Go and Bring run with its reference, and a dead one's run nothing")
{
    TestSetup setup;
    // Your companion folded, for the room the list needs
    pressTarget(setup.panel, ROW, "section:yourCompanion");
    drawFrames(setup.panel, 2);
    pressTarget(setup.panel, ROW, "section:companions");
    drawFrames(setup.panel, 2);

    setup.pressMain(rowKey(CAIT));
    pressTarget(setup.panel, BUTTON, rowKey(CAIT) + "/" + common::text("action.actor.bring.button"));
    REQUIRE(setup.runs.size() == 2);
    CHECK(setup.runs[0].first == areas::actors::ACTOR_GO_TO);
    CHECK(std::get<actions::FormRef>(setup.runs[0].second.at("actor")) == CAIT);
    CHECK(setup.runs[1].first == areas::actors::ACTOR_BRING);

    // a dead companion's row is there, its buttons off
    setup.pressMain(rowKey(DANSE));
    CHECK(setup.runs.size() == 2);
}

TEST_CASE("CompanionsView: Make friendly is enabled only while your companion is hostile, and Calm runs it on them")
{
    TestSetup setup;
    setup.pressMain("companion:makeFriendly");
    CHECK(setup.runs.empty());

    setup.companion->hostile = true;
    drawFrames(setup.panel, 2);
    setup.pressMain("companion:makeFriendly");
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].first == areas::actors::COMPANION_MAKE_FRIENDLY);
    CHECK(std::get<actions::FormRef>(setup.runs[0].second.at("actor")) == PIPER);
}

TEST_CASE("CompanionsView: a hostile companion of the list has Calm in Bring's place, which runs Make friendly on it")
{
    TestSetup setup;
    setup.list.companions[0].hostile = true;
    // Your companion folded, for the room the list needs
    pressTarget(setup.panel, ROW, "section:yourCompanion");
    drawFrames(setup.panel, 2);
    pressTarget(setup.panel, ROW, "section:companions");
    drawFrames(setup.panel, 2);

    CHECK_FALSE(targetAt(BUTTON, rowKey(CAIT) + "/" + common::text("action.actor.bring.button")));
    pressTarget(setup.panel, BUTTON, rowKey(CAIT) + "/" + common::text("action.companion.makeFriendly.button"));
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].first == areas::actors::COMPANION_MAKE_FRIENDLY);
    CHECK(std::get<actions::FormRef>(setup.runs[0].second.at("actor")) == CAIT);

    // Go stays
    setup.pressMain(rowKey(CAIT));
    REQUIRE(setup.runs.size() == 2);
    CHECK(setup.runs[1].first == areas::actors::ACTOR_GO_TO);
}

TEST_CASE("CompanionsView: with no companion the cheats run nothing")
{
    TestSetup setup(false);
    pressTarget(setup.panel, ROW, "section:yourCompanion");
    drawFrames(setup.panel, 2);

    pressTarget(setup.panel, ROW, areas::actors::COMPANION_INFINITE_AMMO);
    CHECK(setup.runs.empty());
}

TEST_CASE("CompanionsView: Acts on the target shows its bar, and with no person picked the rows are disabled and say so")
{
    TestSetup setup;
    CHECK_FALSE(targetAt(BUTTON, areas::target::POINT));

    test_panel::pressName(setup.panel, "companions.actsOn");
    REQUIRE(setup.onTarget);
    setup.companion.reset();
    drawFrames(setup.panel, 2);

    pressTarget(setup.panel, ROW, areas::actors::COMPANION_INFINITE_AMMO);
    CHECK(setup.runs.empty());
    test_panel::pointAt(setup.panel, ROW, areas::actors::COMPANION_INFINITE_AMMO);
    CHECK(setup.panel.helpLine().text().find(common::text("companions.noTarget")) != std::string::npos);

    pressTarget(setup.panel, BUTTON, areas::target::POINT);
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].first == areas::target::POINT);
}
