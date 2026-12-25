#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/player/ReputationActions.h"
#include "areas/target/FactionActions.h"
#include "areas/target/FactionsView.h"

using namespace cheats_tools;
using cheats_tools::player::Relation;
using cheats_tools::records::ListedRecord;
using test_panel::drawFrame;
using test_panel::drawFrames;
using test_panel::pointAt;

namespace
{
    /**
     * The panel with Target » Factions only, over factions of two plugins and an actor in one of them; each run is kept.
     */
    struct TestSetup
    {
        struct Run
        {
            std::string action;
            actions::ParamValues params;
        };

        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        records::RecordIndex index{ { "Fallout4.esm", "Raiders.esp" },
            { { .formId = 0x0001CBED, .plugin = 0, .localId = 0x1CBED, .editorId = "RaiderFaction", .name = "Raider" },
                { .formId = 0x00068043, .plugin = 0, .localId = 0x68043, .editorId = "MinutemenFaction" },
                { .formId = 0x02000801, .plugin = 1, .localId = 0x801, .editorId = "RaidersOfMine" } } };
        std::uint32_t actor = 0xFF001B2E;
        std::map<std::string, int> ranks{ { "RaiderFaction", 0 } };
        std::vector<Run> runs;
        std::shared_ptr<areas::target::FactionsView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<areas::target::FactionsView>(areas::target::FactionsHost{ .index =
                                                                                                  [this] {
                                                                                                      return &index;
                                                                                                  },
                .actor =
                    [this] {
                        return actor;
                    },
                .actorName =
                    [] {
                        return std::string("Raider Waster");
                    },
                .whyNoActor =
                    [] {
                        return std::string("Pick a target first.");
                    },
                .rank = [this](const ListedRecord& listed) -> std::optional<int> {
                    if (actor == 0) {
                        return std::nullopt;
                    }
                    const auto found = ranks.find(listed.editorId);
                    return found == ranks.end() ? -1 : found->second;
                },
                .relation = [](const ListedRecord&) -> std::optional<Relation> {
                    return Relation::Neutral;
                },
                .run =
                    [this](const std::string& action, const actions::ParamValues& params, const ui::RowResultHandler&) {
                        runs.push_back({ action, params });
                    } });
            panel.setAreas({ { .id = "target", .pages = { { .id = "nearby" }, { .id = "factions", .view = view } } } });
            panel.openPage(0, 1);
            drawFrames(panel, 2);
        }

        std::vector<std::string> shown() const
        {
            std::vector<std::string> names;
            for (const auto place : view->listed()) {
                names.push_back(index.records()[place].editorId);
            }
            return names;
        }

        void press(const std::string& key)
        {
            for (const auto& target : ui::controls::targets().targets()) {
                if (target.kind == "row" && target.key == key) {
                    const ImVec2 at(target.rect.Min.x + 20.0f, target.rect.GetCenter().y);
                    for (const bool pressed : { false, false, true, false, false }) {
                        drawFrame(panel, at, pressed);
                    }
                    return;
                }
            }
            FAIL("no row " << key);
        }
    };

    using Names = std::vector<std::string>;
}

TEST_CASE("Factions: the actor's at first, every one with Show, a plugin's with From, and another pick lists its own")
{
    TestSetup setup;
    CHECK(setup.shown() == Names{ "RaiderFaction" });

    setup.view->setShowAll(true);
    drawFrames(setup.panel, 2);
    CHECK(setup.shown() == Names{ "MinutemenFaction", "RaiderFaction", "RaidersOfMine" });

    setup.view->setSource(1);
    drawFrames(setup.panel, 2);
    CHECK(setup.shown() == Names{ "RaidersOfMine" });

    setup.view->setSource(std::nullopt);
    setup.view->setShowAll(false);
    setup.actor = 0x0001A4D7;
    setup.ranks = { { "MinutemenFaction", 1 } };
    drawFrames(setup.panel, 2);
    CHECK(setup.shown() == Names{ "MinutemenFaction" });

    setup.actor = 0;
    drawFrames(setup.panel, 2);
    CHECK(setup.shown().empty());
}

TEST_CASE("Factions: the row takes the actor out of a faction it is in, and the help has its rank and how the faction treats you")
{
    TestSetup setup;
    pointAt(setup.panel, "row", "Fallout4.esm:0x1CBED");
    const std::string help = setup.panel.helpLine().text();
    CHECK(help.find("Raider. Form ID 0001CBED of Fallout4.esm. Raider Waster is in it, at rank 0. It treats you as: Neutral.") != std::string::npos);

    setup.press("Fallout4.esm:0x1CBED");
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].action == areas::target::SET_MEMBER);
    CHECK(setup.runs[0].params == actions::ParamValues{ { "faction", actions::FormRef{ .plugin = "Fallout4.esm", .localId = 0x1CBED } }, { actions::VALUE_PARAM, 0 } });
}

TEST_CASE("Factions: Set on how it treats you steps the relation, with no actor picked too")
{
    TestSetup setup;
    setup.actor = 0;
    setup.view->setShowAll(true);
    setup.view->setRelations(true);
    drawFrames(setup.panel, 2);
    setup.press("Raiders.esp:0x801");
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].action == areas::player::SET_RELATION);
    CHECK(setup.runs[0].params ==
          actions::ParamValues{ { "faction", actions::FormRef{ .plugin = "Raiders.esp", .localId = 0x801 } }, { "relation", static_cast<int>(Relation::Ally) } });
}

TEST_CASE("Factions: with no actor picked a row of its place in it does nothing")
{
    TestSetup setup;
    setup.actor = 0;
    setup.view->setShowAll(true);
    drawFrames(setup.panel, 2);
    setup.press("Raiders.esp:0x801");
    CHECK(setup.runs.empty());
}
