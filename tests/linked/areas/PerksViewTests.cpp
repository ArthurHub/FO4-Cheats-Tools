#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/player/PerkActions.h"
#include "areas/player/PerksView.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::player::PerksView;
using player::PerkRecord;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::pressTarget;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";
    constexpr std::size_t STRENGTH = 0;
    constexpr std::size_t LUCK = 6;

    /**
     * A playable perk record of Fallout4.esm, its form ID also its local one.
     */
    PerkRecord record(const std::uint32_t formId, std::string name, std::optional<std::uint32_t> next = {}, std::optional<std::size_t> special = {}, const int value = 0,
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

    /**
     * The panel with Player » Perks only, over a chart of Iron Fist with three ranks and Big Leagues with two under
     * Strength, Lucky Find with one under Luck, and Ammo Hog under Other. The host's ranks are a map by the perk's
     * local form ID, and its rank change records what it is asked.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        player::PerkChart chart{ { record(0x201, "Iron Fist", 0x202, STRENGTH, 1),
            record(0x202, "Iron Fist", 0x203, STRENGTH, 1, 9),
            record(0x203, "Iron Fist", {}, STRENGTH, 1, 18),
            record(0x101, "Big Leagues", 0x102, STRENGTH, 2),
            record(0x102, "Big Leagues", {}, STRENGTH, 2, 7),
            record(0x401, "Lucky Find", {}, LUCK, 1),
            record(0x501, "Ammo Hog") } };
        bool loaded = true;
        std::map<std::uint32_t, int> ranks;
        std::vector<std::pair<std::string, int>> set;
        std::optional<actions::ActionResult> answer;
        std::shared_ptr<PerksView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            view = std::make_shared<PerksView>(areas::player::PerksHost{ .chart =
                                                                             [this] {
                                                                                 return loaded ? &chart : nullptr;
                                                                             },
                .rank =
                    [this](const player::Perk& perk) {
                        return std::optional(ranks[perk.localId]);
                    },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        CHECK(actionId == areas::player::PERK_RANK);
                        const auto perk = std::get<actions::FormRef>(params.at("perk"));
                        const auto found = std::ranges::find(chart.perks(), perk.localId, &player::Perk::localId);
                        REQUIRE(found != chart.perks().end());
                        set.emplace_back(found->name, std::get<int>(params.at("rank")));
                        onResult(answer.value_or(actions::ActionResult::done("Set.")));
                    },
                .rankText =
                    [](const std::uint32_t formId) {
                        return std::format("Text of 0x{:X}", formId);
                    } });
            panel.setAreas({ { .id = "player", .pages = { { .id = "perks", .view = view } } }, { .id = "developer", .pages = { { .id = "session" } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        /**
         * The names of the perks the list shows.
         */
        std::vector<std::string> shownNames() const
        {
            std::vector<std::string> names;
            for (const auto place : view->shownPerks()) {
                names.push_back(chart.perks()[place].name);
            }
            return names;
        }

        /**
         * A press in the middle of a perk's slider track, as the row's target has it.
         */
        void pressTrack(const std::string_view key)
        {
            for (const auto& target : controls::targets().targets()) {
                if (target.kind == ROW && target.key == key) {
                    const controls::SliderLayout layout;
                    const float fromValueBox = (controls::CONTROL_COLUMN_WIDTH - layout.valueWidth) * 0.5f;
                    const ImVec2 at(target.rect.Max.x - ui::slotWidth() - layout.valueWidth - fromValueBox, target.rect.GetCenter().y);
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

TEST_CASE("PerksView: lists the chart's perks by section, Other last, each section a folding heading")
{
    TestSetup setup;

    CHECK(setup.shownNames() == std::vector<std::string>{ "Iron Fist", "Big Leagues", "Lucky Find", "Ammo Hog" });
    CHECK(targetAt(ROW, "section:strength"));
    CHECK(targetAt(ROW, "section:luck"));
    CHECK(targetAt(ROW, "section:other"));
    // a section with no perks has no heading
    CHECK_FALSE(targetAt(ROW, "section:perception"));
    CHECK(targetAt(ROW, "Fallout4.esm:0x201"));
}

TEST_CASE("PerksView: a press on a section's heading folds its perks")
{
    TestSetup setup;

    pressTarget(setup.panel, ROW, "section:strength");
    drawFrames(setup.panel, 2);

    CHECK_FALSE(targetAt(ROW, "Fallout4.esm:0x201"));
    CHECK(targetAt(ROW, "Fallout4.esm:0x401"));
}

TEST_CASE("PerksView: a press on a perk's slider sets its rank, which the row shows while the game reads the one before")
{
    TestSetup setup;

    setup.pressTrack("Fallout4.esm:0x201");

    REQUIRE(setup.set.size() == 1);
    CHECK(setup.set[0].first == "Iron Fist");
    const int rank = setup.set[0].second;
    CHECK(rank > 0);
    CHECK(rank < 3);
    // the game's read is still rank 0
    pointAt(setup.panel, ROW, "Fallout4.esm:0x201");
    CHECK(setup.panel.helpLine().text().find(std::format("Rank {} of 3", rank)) != std::string::npos);
}

TEST_CASE("PerksView: a perk of one rank is a switch")
{
    TestSetup setup;

    pressTarget(setup.panel, ROW, "Fallout4.esm:0x401");

    REQUIRE(setup.set.size() == 1);
    CHECK(setup.set[0] == std::pair<std::string, int>{ "Lucky Find", 1 });
}

TEST_CASE("PerksView: the help line tells the rank, the SPECIAL it needs, the next rank's text with its level, and the plugin")
{
    TestSetup setup;
    setup.ranks[0x201] = 1;

    pointAt(setup.panel, ROW, "Fallout4.esm:0x201");
    CHECK(setup.panel.helpLine().text().find("Rank 1 of 3, needs Strength 1. Rank 2 at level 9: Text of 0x202. From Fallout4.esm.") != std::string::npos);

    // at the top, the last rank's text; under Other, no SPECIAL
    setup.ranks[0x201] = 3;
    pointAt(setup.panel, ROW, "Fallout4.esm:0x201");
    CHECK(setup.panel.helpLine().text().find("Rank 3 of 3, needs Strength 1. Rank 3: Text of 0x203.") != std::string::npos);
    pointAt(setup.panel, ROW, "Fallout4.esm:0x501");
    CHECK(setup.panel.helpLine().text().find("Rank 0 of 1. Rank 1: Text of 0x501. From Fallout4.esm.") != std::string::npos);
}

TEST_CASE("PerksView: a change the game refuses keeps its result with the row")
{
    TestSetup setup;
    setup.answer = actions::ActionResult::refused("Not changed: no player.");

    pressTarget(setup.panel, ROW, "Fallout4.esm:0x401");
    pointAt(setup.panel, ROW, "Fallout4.esm:0x401");

    CHECK(setup.panel.helpLine().text().find("Not changed: no player.") != std::string::npos);
}

TEST_CASE("PerksView: the search lists only the perks it finds")
{
    TestSetup setup;

    setup.panel.setSearchQuery("lea");
    drawFrames(setup.panel, 2);
    CHECK(setup.shownNames() == std::vector<std::string>{ "Big Leagues" });
    CHECK(targetAt(ROW, "Fallout4.esm:0x101"));
}

TEST_CASE("PerksView: the area list's search counts the perks it finds")
{
    TestSetup setup;

    CHECK(setup.view->search(search::SearchQuery("f")) == 2);
    CHECK(setup.view->search(search::SearchQuery()) == 0);
}

TEST_CASE("PerksView: before the game's data is loaded, it lists nothing")
{
    TestSetup setup;
    setup.loaded = false;
    setup.panel.openFrontPage();
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    CHECK_FALSE(targetAt(ROW, "section:strength"));
}
