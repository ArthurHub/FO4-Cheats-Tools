#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/player/ReputationActions.h"
#include "areas/player/ReputationView.h"
#include "core/common/Texts.h"

using namespace cheats_tools;
using areas::player::ReputationFaction;
using areas::player::ReputationRead;
using areas::player::ReputationView;
using cheats_tools::player::Relation;
using test_panel::drawFrame;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";

    ReputationFaction faction(const std::string& name, const std::string& section, const std::uint32_t localId, const std::string& plugin = "Fallout4.esm")
    {
        return { .name = name, .section = section, .plugin = plugin, .localId = localId };
    }

    /**
     * A row's rectangle as the last frame drew it, by its key.
     */
    ImRect rowOf(const std::string_view key)
    {
        for (const auto& target : controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                return target.rect;
            }
        }
        FAIL("no row " << key);
        return {};
    }

    /**
     * The panel with Player » Reputation only, over the read given: a faction of MissingMod.esp is not loaded, the
     * others start Neutral (the Gunners Enemy), their defaults the same. The host records each set, and a set takes.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        ReputationRead read{ .factions = { faction("Minutemen", "major", 0x68043),
                                 faction("Gunners", "minor", 0x58303),
                                 faction("Deathclaws", "creatures", 0x1E722),
                                 faction("Mod faction", "Mods", 0x800, "MyMod.esl"),
                                 faction("Missing", "minor", 0x801, "MissingMod.esp"),
                                 faction("Railroad", "major", 0x994F6) } };
        std::map<std::uint32_t, Relation> relations{ { 0x58303, Relation::Enemy } };
        bool playerLoaded = true;
        std::vector<std::pair<actions::FormRef, int>> sets;
        std::shared_ptr<ReputationView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<ReputationView>(areas::player::ReputationHost{ .factions =
                                                                                       [this] {
                                                                                           return read;
                                                                                       },
                .loaded =
                    [](const ReputationFaction& entry) {
                        return entry.plugin != "MissingMod.esp";
                    },
                .relation = [this](const ReputationFaction& entry) -> std::optional<Relation> {
                    if (!playerLoaded) {
                        return std::nullopt;
                    }
                    const auto found = relations.find(entry.localId);
                    return found != relations.end() ? found->second : Relation::Neutral;
                },
                .byDefault = [](const ReputationFaction& entry) -> std::optional<Relation> {
                    return entry.localId == 0x58303 ? Relation::Enemy : Relation::Neutral;
                },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        CHECK(actionId == areas::player::SET_RELATION);
                        const auto ref = std::get<actions::FormRef>(params.at("faction"));
                        const int relation = std::get<int>(params.at("relation"));
                        sets.emplace_back(ref, relation);
                        relations[ref.localId] = static_cast<Relation>(relation);
                        onResult(actions::ActionResult::done(""));
                    } });
            panel.setAreas({ { .id = "player", .pages = { { .id = "reputation", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        void press(const ImVec2 at)
        {
            for (const bool pressed : { false, false, true, false, false }) {
                drawFrame(panel, at, pressed);
            }
        }
    };
}

TEST_CASE("ReputationView: the factions by section, the shipped ones first in their order, Creatures folded at first, a plugin not loaded left out")
{
    TestSetup setup;

    CHECK(setup.view->shownFactions() == std::vector<std::string>{ "Minutemen", "Railroad", "Gunners", "Deathclaws", "Mod faction" });
    CHECK(setup.view->notLoaded() == 1);
    CHECK(targetAt(ROW, "section:major"));
    CHECK(targetAt(ROW, "section:creatures"));
    CHECK(targetAt(ROW, "section:Mods"));
    CHECK(targetAt(ROW, ReputationView::rowKey(setup.read.factions[0])));
    CHECK_FALSE(targetAt(ROW, ReputationView::rowKey(setup.read.factions[2])));

    test_panel::pressTarget(setup.panel, ROW, "section:creatures");
    drawFrames(setup.panel, 2);
    CHECK(targetAt(ROW, ReputationView::rowKey(setup.read.factions[2])));
}

TEST_CASE("ReputationView: a press steps a faction's relation and sets it with its form")
{
    TestSetup setup;

    const auto row = rowOf(ReputationView::rowKey(setup.read.factions[0]));
    setup.press(ImVec2(row.Min.x + 20.0f, row.GetCenter().y));
    REQUIRE(setup.sets.size() == 1);
    CHECK(setup.sets[0].first == actions::FormRef{ .plugin = "Fallout4.esm", .localId = 0x68043 });
    CHECK(setup.sets[0].second == static_cast<int>(Relation::Ally));
}

TEST_CASE("ReputationView: the help line says how the faction treats you, and its default")
{
    TestSetup setup;

    pointAt(setup.panel, ROW, ReputationView::rowKey(setup.read.factions[1]));
    const auto help = setup.panel.helpLine().text();
    CHECK(help.find(common::formatText("reputation.row.help", "Gunners")) != std::string::npos);
    CHECK(help.find(common::formatText("player.value.default", common::text("reputation.relation.enemy"))) != std::string::npos);
}

TEST_CASE("ReputationView: with no player loaded the rows are there but set nothing")
{
    TestSetup setup;
    setup.playerLoaded = false;
    drawFrames(setup.panel, 2);

    const auto row = rowOf(ReputationView::rowKey(setup.read.factions[0]));
    setup.press(ImVec2(row.Min.x + 20.0f, row.GetCenter().y));
    CHECK(setup.sets.empty());
}

TEST_CASE("ReputationView: the search finds a faction by its name, and counts those in the load order")
{
    TestSetup setup;

    setup.panel.setSearchQuery("rail");
    drawFrames(setup.panel, 2);
    CHECK(setup.view->shownFactions() == std::vector<std::string>{ "Railroad" });
    CHECK(setup.view->search(search::SearchQuery("missing")) == 0);
    CHECK(setup.view->search(search::SearchQuery("gunners")) == 1);
}

TEST_CASE("ReputationView: a file with an error lists no faction")
{
    TestSetup setup;
    setup.read = ReputationRead{ .error = "line 3: expected a value" };
    setup.view->shown(false);
    drawFrames(setup.panel, 2);
    CHECK(setup.view->shownFactions().empty());
    CHECK(setup.view->notLoaded() == 0);
}
