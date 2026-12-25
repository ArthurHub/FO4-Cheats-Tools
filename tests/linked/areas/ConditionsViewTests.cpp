#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/conditions/ConditionTexts.h"
#include "areas/conditions/ConditionsPageView.h"
#include "areas/conditions/ConditionsView.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"
#include "core/imgui/controls/Targets.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::conditions::ConditionsPageView;
using areas::conditions::ConditionsView;
using areas::conditions::NamedOwner;
using areas::conditions::Owner;
using areas::conditions::OwnerConditions;
using areas::conditions::OwnerKind;
using f4cf::game::ConditionLine;
using f4cf::game::ConditionNeed;
using f4cf::game::ConditionResult;
using f4cf::game::ConditionSubject;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";

    ConditionLine line(std::string function, const bool orNext = false, const ConditionSubject subject = ConditionSubject::Self)
    {
        return { .function = std::move(function), .comparison = "==", .value = { .whole = 1 }, .subject = subject, .orNext = orNext };
    }

    /**
     * The panel with Developer » Conditions only: a package, an effect, and a chart of two perks. What each has is a map
     * by its form ID, and the reads are counted.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        player::PerkChart chart{ { { .formId = 0x201, .plugin = "Fallout4.esm", .localId = 0x201, .name = "Iron Fist", .playable = true, .special = 0, .specialValue = 1 },
            { .formId = 0x101, .plugin = "Fallout4.esm", .localId = 0x101, .name = "Big Leagues", .playable = true, .special = 0, .specialValue = 2 } } };
        std::vector<NamedOwner> active{ { .owner = { .kind = OwnerKind::Package, .formId = 0x11 }, .name = "PlayerDefaultPackage" },
            { .owner = { .kind = OwnerKind::Effect, .formId = 0x22, .effect = 3 }, .name = "Fortify Strength", .detail = "Grape Mentats" } };
        std::map<std::uint32_t, OwnerConditions> conditions;
        std::vector<Owner> opened;
        std::shared_ptr<ConditionsView> view;

        TestSetup()
        {
            test_texts::loadEnglish();
            conditions[0x11] = { .name = "PlayerDefaultPackage", .formId = 0x11, .result = ConditionResult::True };
            conditions[0x22] = { .name = "Fortify Strength", .formId = 0x22, .result = ConditionResult::NotEvaluated };
            conditions[0x201] = { .name = "Iron Fist", .formId = 0x201, .result = ConditionResult::False };
            view = std::make_shared<ConditionsView>(areas::conditions::ConditionsHost{ .active =
                                                                                           [this] {
                                                                                               return active;
                                                                                           },
                .chart =
                    [this] {
                        return &chart;
                    },
                .read =
                    [this](const Owner& owner) {
                        const auto found = conditions.find(owner.formId);
                        return found == conditions.end() ? std::nullopt : std::optional(found->second);
                    },
                .open =
                    [this](const Owner& owner, const std::string&) {
                        opened.push_back(owner);
                    } });
            panel.setAreas({ { .id = "developer", .pages = { { .id = "conditions", .view = view } } } });
            panel.openPage(0, 0);
            drawFrames(panel, 2);
        }

        /**
         * The names of the rows in the list's order, its sections' ids before theirs.
         */
        std::vector<std::string> shown() const
        {
            std::vector<std::string> names;
            for (const auto& [id, owners] : view->sections()) {
                names.push_back(id);
                for (const auto& owner : owners) {
                    names.push_back(owner.name);
                }
            }
            return names;
        }
    };

    /**
     * Presses the middle of a row's Open button, in the value's place before the slot.
     */
    void pressOpen(TestSetup& setup, const std::string_view key)
    {
        for (const auto& target : f4cf::imgui::controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                const f4cf::imgui::controls::SliderLayout layout;
                for (const bool pressed : { false, false, true, false, false }) {
                    test_panel::drawFrame(setup.panel, ImVec2(target.rect.Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, target.rect.GetCenter().y), pressed);
                }
                return;
            }
        }
        FAIL("no row " << key);
    }
}

TEST_CASE("ConditionsView: the package, the effects and the perks, each with whether its conditions hold")
{
    TestSetup setup;
    CHECK(setup.shown() == std::vector<std::string>{ "package", "PlayerDefaultPackage", "effects", "Fortify Strength", "perks", "Big Leagues", "Iron Fist" });

    pointAt(setup.panel, ROW, "perk:00000201:0");
    CHECK(setup.panel.helpLine().text().find(common::text("conditions.row.doesNotHold")) != std::string::npos);
    pressOpen(setup, "effect:00000022:3");
    REQUIRE(setup.opened.size() == 1);
    CHECK(setup.opened[0] == Owner{ .kind = OwnerKind::Effect, .formId = 0x22, .effect = 3 });
}

TEST_CASE("ConditionsView: an effect that ends leaves the list, and a search narrows it")
{
    TestSetup setup;
    setup.active.pop_back();
    setup.view->shown(false);
    drawFrames(setup.panel, 2);
    CHECK(setup.shown() == std::vector<std::string>{ "package", "PlayerDefaultPackage", "perks", "Big Leagues", "Iron Fist" });

    setup.panel.setSearchQuery("iron");
    drawFrames(setup.panel, 2);
    CHECK(setup.shown() == std::vector<std::string>{ "perks", "Iron Fist" });
}

TEST_CASE("ConditionsPageView: each line has its result, and why where it was not evaluated")
{
    TestSetup setup;
    OwnerConditions owner{ .name = "Iron Fist",
        .plugin = "Fallout4.esm",
        .formId = 0x201,
        .groups = { { .id = "perkRank",
            .part = "2",
            .conditions = { .lines = { line("GetIsSex", true), line("IsInCombat", false, ConditionSubject::QuestAlias) },
                .checks = { { .result = ConditionResult::False }, { .needs = ConditionNeed::QuestAlias } },
                .result = ConditionResult::NotEvaluated },
            .level = 9,
            .levelReached = true } } };
    CHECK(owner.groups[0].result() == ConditionResult::NotEvaluated);
    std::optional<OwnerConditions> read = owner;
    const auto page = std::make_shared<ConditionsPageView>(
        [&read](const Owner&) {
            return read;
        },
        Owner{ .kind = OwnerKind::Perk, .formId = 0x201 });
    setup.panel.openChild(page, "Iron Fist");
    drawFrames(setup.panel, 2);

    CHECK(targetAt(ROW, "list:0:whole"));
    CHECK(targetAt(ROW, "list:0:level"));
    pointAt(setup.panel, ROW, "list:0:0");
    CHECK(setup.panel.helpLine().text().find("GetIsSex == 1. " + common::text("conditions.line.false.help")) != std::string::npos);
    pointAt(setup.panel, ROW, "list:0:1");
    CHECK(setup.panel.helpLine().text().find(common::text("conditions.needs.questAlias")) != std::string::npos);

    // the level not reached settles it
    owner.groups[0].levelReached = false;
    CHECK(owner.groups[0].result() == ConditionResult::False);
}

TEST_CASE("ConditionTexts: the word that ties a line to the one before it")
{
    test_texts::loadEnglish();
    CHECK(areas::conditions::wordText(true, false) == "If");
    CHECK(areas::conditions::wordText(false, false) == "and");
    CHECK(areas::conditions::wordText(false, true) == "or");
    CHECK(areas::conditions::needText(ConditionNeed::None).empty());
    CHECK(areas::conditions::needText(ConditionNeed::EntryPoint).starts_with("Not evaluated"));
}
