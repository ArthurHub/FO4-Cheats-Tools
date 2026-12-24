#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/developer/lists/ListActions.h"
#include "areas/developer/lists/ListPageView.h"
#include "areas/developer/lists/ListsView.h"
#include "core/imgui/controls/Targets.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using namespace cheats_tools::areas::developer;
using cheats_tools::lists::LeveledFacts;
using cheats_tools::lists::LeveledIndex;
using cheats_tools::lists::ListKind;
using test_panel::drawFrame;
using test_panel::drawFrames;
using test_panel::pointAt;
using test_panel::targetAt;

namespace
{
    constexpr std::string_view ROW = "row";

    /**
     * The panel with Developer » Leveled lists only, over three lists of two plugins, one of which holds another; a
     * list's Open opens its page as the module does, and each run is kept with what gives its result.
     */
    struct TestSetup
    {
        struct Run
        {
            std::string action;
            actions::ParamValues params;
            ui::RowResultHandler onResult;
        };

        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        LeveledIndex index{ { "Fallout4.esm", "DLCCoast.esm" },
            { { .formId = 0x0001ED2F, .plugin = 0, .localId = 0x1ED2F, .editorId = "LL_Ammo_38", .kind = ListKind::Items },
                { .formId = 0x000A5D5C, .plugin = 0, .localId = 0xA5D5C, .editorId = "LL_Ammo_Any", .kind = ListKind::Items },
                { .formId = 0x0300A1B2, .plugin = 1, .localId = 0xA1B2, .editorId = "DLC03_LCharTrapper", .kind = ListKind::Npcs } } };
        std::map<std::uint32_t, LeveledFacts> facts{ { 0x0001ED2F,
                                                         { .formId = 0x0001ED2F,
                                                             .editorId = "LL_Ammo_38",
                                                             .plugin = "Fallout4.esm",
                                                             .localId = 0x1ED2F,
                                                             .entries = { { .formId = 0x0004CE87, .name = ".38 Round", .level = 1, .count = 24, .chanceNone = 25 },
                                                                 { .formId = 0x0700080C, .name = "Hollow Point Round", .level = 5, .count = 1, .byScript = true } } } },
            { 0x000A5D5C,
                { .formId = 0x000A5D5C,
                    .editorId = "LL_Ammo_Any",
                    .plugin = "Fallout4.esm",
                    .localId = 0xA5D5C,
                    .entries = { { .formId = 0x0001ED2F, .name = "LL_Ammo_38", .level = 1, .count = 1, .isList = true } } } },
            { 0x0300A1B2, { .formId = 0x0300A1B2, .editorId = "DLC03_LCharTrapper", .plugin = "DLCCoast.esm", .localId = 0xA1B2, .kind = ListKind::Npcs } } };
        std::shared_ptr<areas::developer::lists::ListsView> view;
        std::vector<Run> runs;

        TestSetup()
        {
            test_texts::loadEnglish();
            areas::developer::lists::registerListActions(registry);
            view = std::make_shared<areas::developer::lists::ListsView>(areas::developer::lists::ListsHost{ .index =
                                                                                                                [this] {
                                                                                                                    return &index;
                                                                                                                },
                .open =
                    [this](const std::uint32_t formId) {
                        open(formId);
                    } });
            panel.setAreas({ { .id = "world", .pages = { { .id = "time" } } }, { .id = "developer", .pages = { { .id = "console" }, { .id = "lists", .view = view } } } });
            panel.openPage(1, 1);
            drawFrames(panel, 2);
        }

        void open(const std::uint32_t formId)
        {
            panel.openChild(std::make_shared<areas::developer::lists::ListPageView>(
                                areas::developer::lists::ListPageHost{ .facts = [this](const std::uint32_t id) -> std::optional<LeveledFacts> {
                                                                          const auto found = facts.find(id);
                                                                          return found == facts.end() ? std::nullopt : std::optional(found->second);
                                                                      },
                                    .open =
                                        [this](const std::uint32_t id) {
                                            open(id);
                                        },
                                    .run =
                                        [this](const std::string& action, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                                            runs.push_back({ action, params, std::move(onResult) });
                                        } },
                                formId),
                facts.contains(formId) ? facts[formId].editorId : "gone");
        }

        std::vector<std::pair<std::string, std::vector<std::string>>> shown() const
        {
            std::vector<std::pair<std::string, std::vector<std::string>>> sections;
            for (const auto& [id, places] : view->sections()) {
                std::vector<std::string> names;
                for (const auto place : places) {
                    names.push_back(index.lists()[place].editorId);
                }
                sections.emplace_back(id, std::move(names));
            }
            return sections;
        }

        std::string help() const
        {
            return std::string(panel.helpLine().text());
        }
    };

    /**
     * A press on a row's button, before the slot at its right; its middle is the name, or the amount's slider.
     */
    bool pressButton(ui::ToolPanel& panel, const std::string_view key)
    {
        for (const auto& target : ui::controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                const ImVec2 at(target.rect.Max.x - ui::slotWidth() - 20.0f, target.rect.GetCenter().y);
                bool acted = false;
                for (const bool pressed : { false, false, true, false, false }) {
                    drawFrame(panel, at, pressed);
                    acted = acted || panel.pressActed();
                }
                return acted;
            }
        }
        return false;
    }

    using Shown = std::vector<std::pair<std::string, std::vector<std::string>>>;
}

TEST_CASE("Leveled lists: every list by what it gives, narrowed by From, Type and the search")
{
    TestSetup setup;
    CHECK(setup.shown() == Shown{ { "items", { "LL_Ammo_38", "LL_Ammo_Any" } }, { "npcs", { "DLC03_LCharTrapper" } } });

    setup.view->setSource(1);
    drawFrames(setup.panel, 2);
    CHECK(setup.shown() == Shown{ { "npcs", { "DLC03_LCharTrapper" } } });

    setup.view->setSource(std::nullopt);
    setup.view->setKind(ListKind::Items);
    drawFrames(setup.panel, 2);
    CHECK(setup.shown() == Shown{ { "items", { "LL_Ammo_38", "LL_Ammo_Any" } } });

    setup.view->setKind(std::nullopt);
    setup.panel.setSearchQuery("ammo 38");
    drawFrames(setup.panel, 2);
    CHECK(setup.shown() == Shown{ { "items", { "LL_Ammo_38" } } });
}

TEST_CASE("Leveled lists: Open shows a list's page, a list in it its own, and Back goes back one at a time")
{
    TestSetup setup;
    CHECK(pressButton(setup.panel, "Fallout4.esm:0xA5D5C"));
    drawFrames(setup.panel, 2);
    REQUIRE(setup.panel.child());
    CHECK(setup.panel.child()->name == "LL_Ammo_Any");

    CHECK(pressButton(setup.panel, "list:0"));
    drawFrames(setup.panel, 2);
    REQUIRE(setup.panel.child());
    CHECK(setup.panel.child()->name == "LL_Ammo_38");
    CHECK(targetAt(ROW, "entry:1"));

    CHECK(setup.panel.back());
    drawFrames(setup.panel, 2);
    REQUIRE(setup.panel.child());
    CHECK(setup.panel.child()->name == "LL_Ammo_Any");

    CHECK(setup.panel.back());
    drawFrames(setup.panel, 2);
    CHECK_FALSE(setup.panel.child());
    CHECK(targetAt(ROW, "Fallout4.esm:0xA5D5C"));
}

TEST_CASE("Leveled lists: an entry's help has its level, count, chance of nothing, and a script's mark")
{
    TestSetup setup;
    setup.open(0x0001ED2F);
    drawFrames(setup.panel, 2);

    pointAt(setup.panel, ROW, "entry:0");
    CHECK(setup.help().find("From level 1, 24 at a time. Form ID 0004CE87. It gives nothing 25%") != std::string::npos);
    CHECK(setup.help().find("script") == std::string::npos);
    pointAt(setup.panel, ROW, "entry:1");
    CHECK(setup.help().find("A script added it") != std::string::npos);
}

TEST_CASE("Leveled lists: Roll runs with the list, Spawn for a list of NPCs, and a result after the page is closed is safe")
{
    TestSetup setup;
    setup.open(0x0001ED2F);
    drawFrames(setup.panel, 2);
    pressButton(setup.panel, "list:give");
    REQUIRE(setup.runs.size() == 1);
    CHECK(setup.runs[0].action == areas::developer::lists::ROLL_LIST);
    CHECK(setup.runs[0].params == actions::ParamValues{ { "list", actions::FormRef{ .plugin = "Fallout4.esm", .localId = 0x1ED2F } }, { "count", 1 } });

    setup.runs[0].onResult(actions::ActionResult::done("Rolled it."));
    pointAt(setup.panel, ROW, "list:give");
    CHECK(setup.help().find("Rolled it.") != std::string::npos);
    setup.panel.back();
    drawFrames(setup.panel, 2);
    setup.runs[0].onResult(actions::ActionResult::done("Rolled it again."));

    setup.open(0x0300A1B2);
    drawFrames(setup.panel, 2);
    pressButton(setup.panel, "list:give");
    REQUIRE(setup.runs.size() == 2);
    CHECK(setup.runs[1].action == areas::developer::lists::SPAWN_LIST);
}

TEST_CASE("Leveled lists: a list the game does not have says so, with nothing to run")
{
    TestSetup setup;
    setup.open(0x999);
    drawFrames(setup.panel, 2);
    CHECK_FALSE(targetAt(ROW, "list:give"));
}
