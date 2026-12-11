#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/world/QuestsView.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::world::QuestsView;
using cheats_tools::world::QuestState;
using test_panel::drawFrames;

namespace
{
    constexpr std::string_view ROW = "row";

    /**
     * The panel with World » Quests only, over an index of six quests of two plugins: two running, one completed and
     * running, one failed, one never started, and a dialogue quest of type None; whose states the test sets, and whose
     * Open records what it opens.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        cheats_tools::world::QuestIndex index{ { "Fallout4.esm", "DLCCoast.esm" },
            { { .formId = 0x0001CC2A, .plugin = 0, .localId = 0x1CC2A, .editorId = "MQ102", .name = "Out of Time", .type = 1 },
                { .formId = 0x001A001C, .plugin = 0, .localId = 0x1A001C, .editorId = "Min00", .name = "When Freedom Calls", .type = 4 },
                { .formId = 0x00022A07, .plugin = 0, .localId = 0x22A07, .editorId = "MS16", .name = "The Big Dig", .type = 7 },
                { .formId = 0x000B1752, .plugin = 0, .localId = 0xB1752, .editorId = "MQ206", .name = "The Molecular Level", .type = 1 },
                { .formId = 0x00022E75, .plugin = 0, .localId = 0x22E75, .editorId = "DialogueDiamondCityPlayer", .name = "Player lines", .type = 0 },
                { .formId = 0x03001B3E, .plugin = 1, .localId = 0x1B3E, .editorId = "DLC03MQ00", .name = "Far From Home", .type = 11 },
                { .formId = 0x00060000, .plugin = 0, .localId = 0x60000, .editorId = "BoS100Fight", .name = "[BoS100 Fight Controller]", .type = 2 } } };
        std::map<std::uint32_t, QuestState> states{ { 0x0001CC2A, { .running = true, .completed = true } },
            { 0x001A001C, { .running = true, .shown = true } },
            { 0x00022A07, { .running = true, .shown = true } },
            { 0x03001B3E, { .failed = true } } };
        std::vector<cheats_tools::world::QuestIndex::Options> options;
        std::vector<std::uint32_t> opened;
        bool canOpen = false;
        std::shared_ptr<QuestsView> view;

        TestSetup(const bool withOpen = false)
        {
            test_texts::loadEnglish();
            areas::world::QuestsHost host{ .index = [this]() -> const cheats_tools::world::QuestIndex* {
                                              return &index;
                                          },
                .state = [this](const std::uint32_t formId) -> std::optional<QuestState> {
                    const auto found = states.find(formId);
                    return found == states.end() ? QuestState{} : found->second;
                },
                .setOptions =
                    [this](const cheats_tools::world::QuestIndex::Options& set) {
                        options.push_back(set);
                        index.setOptions(set);
                    } };
            if (withOpen) {
                host.open = [this](const std::uint32_t formId) {
                    opened.push_back(formId);
                };
            }
            view = std::make_shared<QuestsView>(std::move(host));
            panel.setAreas({ { .id = "world", .pages = { { .id = "quests", .view = view } } }, { .id = "developer", .pages = { { .id = "console" } } } });
        }

        /**
         * The sections' ids and the names of their quests, as the list last took them.
         */
        std::vector<std::pair<std::string, std::vector<std::string>>> shown() const
        {
            std::vector<std::pair<std::string, std::vector<std::string>>> sections;
            for (const auto& [id, quests] : view->sections()) {
                std::vector<std::string> names;
                for (const auto place : quests) {
                    names.push_back(view->rowName(index, place));
                }
                sections.emplace_back(id, std::move(names));
            }
            return sections;
        }
    };

    using Sections = std::vector<std::pair<std::string, std::vector<std::string>>>;

    /**
     * Presses the middle of a row's Open button, in the value's place before the slot; false where the row is not drawn.
     */
    void pressOpen(TestSetup& setup, const std::string_view key)
    {
        for (const auto& target : controls::targets().targets()) {
            if (target.kind == ROW && target.key == key) {
                const controls::SliderLayout layout;
                for (const bool pressed : { false, false, true, false, false }) {
                    test_panel::drawFrame(setup.panel, ImVec2(target.rect.Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, target.rect.GetCenter().y), pressed);
                }
                return;
            }
        }
        FAIL("no row " << key);
    }
}

TEST_CASE("QuestsView: lists the Pip-Boy's quests by status, completed and failed under Completed, with From and Type above them")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    CHECK(setup.shown() ==
          Sections{ { "running", { "The Big Dig", "When Freedom Calls" } }, { "completed", { "Far From Home", "Out of Time" } }, { "notRunning", { "The Molecular Level" } } });
    CHECK(test_panel::targetAt(ROW, "quests.from"));
    CHECK(test_panel::targetAt(ROW, "quests.type"));
    CHECK(test_panel::targetAt(ROW, "quests.options"));
    CHECK(test_panel::targetAt(ROW, "Fallout4.esm:0x22A07"));
    // Completed and Not running start folded
    CHECK_FALSE(test_panel::targetAt(ROW, "Fallout4.esm:0x1CC2A"));
    CHECK(test_panel::targetAt(ROW, "section:completed"));
}

TEST_CASE("QuestsView: a quest that moves on changes section at the next read of the states")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    setup.states[0x000B1752] = { .running = true, .shown = true, .stage = 10 };
    setup.view->questsChanged();
    drawFrames(setup.panel, 1);
    CHECK(setup.shown().front() == std::pair<std::string, std::vector<std::string>>{ "running", { "The Big Dig", "The Molecular Level", "When Freedom Calls" } });
}

TEST_CASE("QuestsView: a running quest that shows no objective is under Running, not shown, folded at first")
{
    TestSetup setup;
    setup.states[0x001A001C] = { .running = true };
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    CHECK(setup.shown() == Sections{ { "running", { "The Big Dig" } },
                               { "runningNotShown", { "When Freedom Calls" } },
                               { "completed", { "Far From Home", "Out of Time" } },
                               { "notRunning", { "The Molecular Level" } } });
    CHECK(test_panel::targetAt(ROW, "section:runningNotShown"));
    CHECK_FALSE(test_panel::targetAt(ROW, "Fallout4.esm:0x1A001C"));
}

TEST_CASE("QuestsView: a running quest shows the name the game fills in, at its place by the name with its tokens")
{
    TestSetup setup;
    setup.index = cheats_tools::world::QuestIndex{ { "Fallout4.esm" },
        { { .formId = 0x000A1412, .plugin = 0, .localId = 0xA1412, .editorId = "MinRadiantOwned01", .name = "Defend <Alias=ActualLocation>", .type = 4 },
            { .formId = 0x00157CA5, .plugin = 0, .localId = 0x157CA5, .editorId = "MinRecruit04", .name = "<Alias=ActualLocation>: Greenskins", .type = 4 },
            { .formId = 0x001A001C, .plugin = 0, .localId = 0x1A001C, .editorId = "Min00", .name = "When Freedom Calls", .type = 4 } } };
    setup.states = { { 0x000A1412, { .running = true, .shown = true, .name = "Defend Sanctuary Hills" } }, { 0x001A001C, { .running = true, .shown = true } } };
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    CHECK(setup.shown() == Sections{ { "running", { "Defend Sanctuary Hills", "When Freedom Calls" } }, { "notRunning", { "Greenskins" } } });
}

TEST_CASE("QuestsView: From and Type narrow the list, and a type the game does not name is listed by its number")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    setup.view->setType(1);
    drawFrames(setup.panel, 1);
    CHECK(setup.shown() == Sections{ { "completed", { "Out of Time" } }, { "notRunning", { "The Molecular Level" } } });

    setup.view->setType(std::nullopt);
    setup.view->setSource(*setup.index.sourceById("DLCCoast.esm"));
    drawFrames(setup.panel, 1);
    CHECK(setup.shown() == Sections{ { "completed", { "Far From Home" } } });
    CHECK(common::text("quest.type.main") == "Main");
    CHECK(common::formatText("quest.type.number", 11) == "Type 11");
}

TEST_CASE("QuestsView: Pip-Boy quests only off lists the quests of type None too, for the session")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    test_panel::pressTarget(setup.panel, ROW, "quests.options");
    test_panel::pressTarget(setup.panel, ROW, "quests.option.pipBoyOnly");
    drawFrames(setup.panel, 1);
    REQUIRE(setup.options.size() == 1);
    CHECK_FALSE(setup.options[0].pipBoyOnly);
    CHECK(setup.options[0].hideControl);
    REQUIRE(setup.shown().size() == 3);
    CHECK(setup.shown()[2].second == std::vector<std::string>{ "Player lines", "The Molecular Level" });
}

TEST_CASE("QuestsView: Hide control quests off lists the quests named in brackets too, for the session")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);

    test_panel::pressTarget(setup.panel, ROW, "quests.options");
    test_panel::pressTarget(setup.panel, ROW, "quests.option.hideControl");
    drawFrames(setup.panel, 1);
    REQUIRE(setup.options.size() == 1);
    CHECK(setup.options[0].pipBoyOnly);
    CHECK_FALSE(setup.options[0].hideControl);
    REQUIRE(setup.shown().size() == 3);
    CHECK(setup.shown()[2].second == std::vector<std::string>{ "[BoS100 Fight Controller]", "The Molecular Level" });
}

TEST_CASE("QuestsView: the search counts the quests of every plugin and type, by name, editor ID or form ID, and opening by it sets From and Type to All")
{
    TestSetup setup;
    setup.panel.openPage(0, 0);
    setup.view->setSource(*setup.index.sourceById("DLCCoast.esm"));
    setup.view->setType(11);
    drawFrames(setup.panel, 2);

    CHECK(setup.view->search(search::SearchQuery("molecular")) == 1);
    CHECK(setup.view->search(search::SearchQuery("MQ")) == 3);
    CHECK(setup.view->search(search::SearchQuery("1a001c")) == 1);
    drawFrames(setup.panel, 1);
    CHECK(setup.view->matchesElsewhere() == 1);

    setup.view->shown(true);
    drawFrames(setup.panel, 1);
    CHECK(setup.view->source() == 0);
    CHECK_FALSE(setup.view->type());
    CHECK(setup.shown() == Sections{ { "running", { "When Freedom Calls" } } });
}

TEST_CASE("QuestsView: Open is disabled with no page to open, and opens the quest's page by its form ID where there is one")
{
    {
        TestSetup setup;
        setup.panel.openPage(0, 0);
        drawFrames(setup.panel, 2);
        pressOpen(setup, "Fallout4.esm:0x22A07");
        CHECK(setup.opened.empty());
    }
    TestSetup setup(true);
    setup.panel.openPage(0, 0);
    drawFrames(setup.panel, 2);
    pressOpen(setup, "Fallout4.esm:0x22A07");
    CHECK(setup.opened == std::vector<std::uint32_t>{ 0x00022A07 });
}
