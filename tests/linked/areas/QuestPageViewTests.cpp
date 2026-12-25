#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>
#include <vector>

#include <imgui_internal.h>

#include "../strings/TestTexts.h"
#include "../ui/TestPanel.h"
#include "areas/world/QuestActions.h"
#include "areas/world/QuestPageView.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Sliders.h"
#include "ui/Rows.h"

using namespace cheats_tools;
using areas::world::QuestPageView;
using cheats_tools::world::ObjectiveState;
using cheats_tools::world::QuestProgress;
using test_panel::drawFrames;

namespace
{
    constexpr std::string_view ROW = "row";

    /**
     * A run the page asked for: the action and its params.
     */
    struct Run
    {
        std::string action;
        actions::ParamValues params;
    };

    /**
     * The panel with World » Quests, a stand-in list, and the page of The Molecular Level open under it: running at
     * stage 30 with stages 10 and 20 done, a log entry on 10 and 30, an objective shown, one completed and one not shown yet, and a target
     * in the Mass Fusion building; the test changes its progress and Logged stages only, and the page's runs are recorded, not
     * run.
     */
    struct TestSetup
    {
        test_panel::PanelContext context;
        actions::ActionRegistry registry;
        actions::SessionTracker tracker{ registry };
        ui::ToolPanel panel{ registry, tracker };
        QuestProgress progress{ .state = { .running = true, .shown = true, .stage = 30 },
            .stages = { { .index = 10, .done = true }, { .index = 20, .done = true }, { .index = 30, .done = true }, { .index = 40 } },
            .objectives = { { .index = 10, .state = ObjectiveState::Shown, .text = "Find the signal interceptor plans" },
                { .index = 20, .state = ObjectiveState::Completed, .text = "Talk to Sturges" },
                { .index = 30, .state = ObjectiveState::Hidden, .text = "Build the signal interceptor" } },
            .aliases = { { .id = 1, .name = "Sturges", .holds = { { .name = "Sturges", .formId = 0x0001A4D8, .plugin = "Fallout4.esm" } } },
                { .id = 2,
                    .name = "Settlers",
                    .kind = cheats_tools::world::AliasKind::Collection,
                    .holds = { { .name = "Marcy Long", .formId = 0x0001A4DA, .plugin = "Fallout4.esm" }, { .name = "Jun Long", .formId = 0x0001A4DB, .plugin = "Fallout4.esm" } } },
                { .id = 3, .name = "Institute", .kind = cheats_tools::world::AliasKind::Location },
                { .id = 4, .name = "Courser", .holds = { { .formId = 0xFF001234 } } } } };
        std::optional<std::string> target = "Mass Fusion building";
        // Logged stages only, off at first so the tests see every stage
        bool loggedOnly = false;
        bool event = false;
        int logReads = 0;
        // the quest's scripts, and what starts it
        std::vector<f4cf::game::AttachedScript> scripts;
        areas::world::QuestOrigin origin;
        std::vector<Run> runs;
        std::shared_ptr<QuestPageView> view;

        explicit TestSetup(const bool eventQuest = false)
        {
            test_texts::loadEnglish();
            view = std::make_shared<QuestPageView>(areas::world::QuestPageHost{ .progress = [this](std::uint32_t) -> std::optional<QuestProgress> {
                                                                                   return progress;
                                                                               },
                .logs =
                    [this](std::uint32_t) {
                        ++logReads;
                        return std::vector<cheats_tools::world::StageLog>{ { .index = 10, .text = "Learned of the teleporter" }, { .index = 30, .text = "Gathering the parts" } };
                    },
                .scripts =
                    [this](std::uint32_t) {
                        return scripts;
                    },
                .origin =
                    [this](std::uint32_t) {
                        return origin;
                    },
                .target =
                    [this](std::uint32_t) {
                        return target;
                    },
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, const ui::RowResultHandler& onResult) {
                        runs.push_back({ actionId, params });
                        onResult(actions::ActionResult::done("Done."));
                    },
                .loggedOnly =
                    [this] {
                        return loggedOnly;
                    },
                .setLoggedOnly =
                    [this](const bool on) {
                        loggedOnly = on;
                    } });
            view->setQuest(
                { .formId = 0x000B1752, .name = "The Molecular Level", .editorId = "MQ206", .plugin = "Fallout4.esm", .localId = 0xB1752, .type = 1, .event = eventQuest });
            panel.setAreas({ { .id = "world", .pages = { { .id = "quests" } } }, { .id = "developer", .pages = { { .id = "console" } } } });
            panel.openPage(0, 0);
            panel.openChild(view, "The Molecular Level");
            drawFrames(panel, 2);
        }

        /**
         * Presses a row's main button, in the value's place before the slot.
         */
        void pressMain(const std::string_view key)
        {
            const auto rect = rowOf(key);
            const controls::SliderLayout layout;
            pressAt(ImVec2(rect.Max.x - ui::slotWidth() - layout.valueWidth * 0.5f, rect.GetCenter().y));
        }

        /**
         * Presses a row's second button, by its target.
         */
        void pressSecond(const std::string_view key, const std::string& text)
        {
            const auto at = test_panel::targetAt("button", std::format("{}/{}", key, text));
            REQUIRE(at);
            pressAt(*at);
        }

        void pressAt(const ImVec2 at)
        {
            for (const bool pressed : { false, false, true, false, false }) {
                test_panel::drawFrame(panel, at, pressed);
            }
        }

        static ImRect rowOf(const std::string_view key)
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
         * Scrolls the content pane to its bottom, where the page's last rows are, and draws it there.
         */
        void scrollToBottom()
        {
            for (auto* window : GImGui->Windows) {
                if (std::string_view(window->Name).find("Content") != std::string_view::npos) {
                    ImGui::SetScrollY(window, window->ScrollMax.y);
                }
            }
            drawFrames(panel, 2);
        }

        [[nodiscard]] std::string ran() const
        {
            return runs.empty() ? std::string() : runs.back().action;
        }
    };

    std::string buttonText(const std::string_view actionId)
    {
        return common::text("action." + std::string(actionId) + ".button");
    }
}

TEST_CASE("QuestPageView: the quest's table, its target, lifecycle, objectives and stages, the log entries read once as it is shown")
{
    TestSetup setup;

    CHECK(setup.logReads == 1);
    for (const auto* key : { "quest:target", "quest:startStop", "quest:completeReset" }) {
        CHECK(test_panel::targetAt(ROW, key));
    }
    setup.scrollToBottom();
    for (const auto* key : { "objective:20", "stage:10", "stage:40" }) {
        CHECK(test_panel::targetAt(ROW, key));
    }
    drawFrames(setup.panel, 2);
    CHECK(setup.logReads == 1);
}

TEST_CASE("QuestPageView: Stop runs on a running quest and Start does not; Start runs on a stopped one and Stop does not")
{
    TestSetup setup;
    setup.pressMain("quest:startStop");
    CHECK(setup.runs.empty());
    setup.pressSecond("quest:startStop", buttonText(areas::world::STOP_QUEST));
    CHECK(setup.ran() == areas::world::STOP_QUEST);
    CHECK(std::get<actions::FormRef>(setup.runs.back().params.at("quest")) == actions::FormRef{ .plugin = "Fallout4.esm", .localId = 0xB1752 });

    setup.runs.clear();
    setup.progress.state.running = false;
    drawFrames(setup.panel, 1);
    setup.pressSecond("quest:startStop", buttonText(areas::world::STOP_QUEST));
    CHECK(setup.runs.empty());
    setup.pressMain("quest:startStop");
    CHECK(setup.ran() == areas::world::START_QUEST);
}

TEST_CASE("QuestPageView: a quest that starts on its event, stopped, has neither Start nor Stop")
{
    TestSetup setup(true);
    setup.progress.state.running = false;
    drawFrames(setup.panel, 1);
    setup.pressMain("quest:startStop");
    setup.pressSecond("quest:startStop", buttonText(areas::world::STOP_QUEST));
    CHECK(setup.runs.empty());
}

TEST_CASE("QuestPageView: Complete is disabled on a completed quest, Reset not")
{
    TestSetup setup;
    setup.progress.state.completed = true;
    drawFrames(setup.panel, 1);
    setup.pressMain("quest:completeReset");
    CHECK(setup.runs.empty());
    setup.pressSecond("quest:completeReset", buttonText(areas::world::RESET_QUEST));
    CHECK(setup.ran() == areas::world::RESET_QUEST);
}

TEST_CASE("QuestPageView: an objective shown completes or fails while the quest runs, one completed and any of a stopped quest not")
{
    TestSetup setup;
    setup.scrollToBottom();
    setup.pressMain("objective:10");
    CHECK(setup.ran() == areas::world::COMPLETE_OBJECTIVE);
    CHECK(std::get<int>(setup.runs.back().params.at("objective")) == 10);
    setup.pressSecond("objective:10", buttonText(areas::world::FAIL_OBJECTIVE));
    CHECK(setup.ran() == areas::world::FAIL_OBJECTIVE);

    setup.runs.clear();
    setup.pressMain("objective:20");
    CHECK(setup.runs.empty());
    setup.progress.state.running = false;
    drawFrames(setup.panel, 1);
    setup.pressMain("objective:10");
    CHECK(setup.runs.empty());
}

TEST_CASE("QuestPageView: an objective not shown yet is listed after the shown ones and shown while the quest runs, with no Fail or Complete")
{
    TestSetup setup;
    setup.scrollToBottom();
    CHECK(setup.rowOf("objective:20").Min.y < setup.rowOf("objective:30").Min.y);
    CHECK_FALSE(test_panel::targetAt("button", std::format("objective:30/{}", buttonText(areas::world::FAIL_OBJECTIVE))));
    test_panel::pointAt(setup.panel, ROW, "objective:30");
    CHECK(setup.panel.helpLine().text().find(common::text("questPage.objective.hidden.help")) != std::string::npos);

    setup.pressMain("objective:30");
    CHECK(setup.ran() == areas::world::SHOW_OBJECTIVE);
    CHECK(std::get<int>(setup.runs.back().params.at("objective")) == 30);

    setup.runs.clear();
    setup.progress.state.running = false;
    drawFrames(setup.panel, 1);
    setup.pressMain("objective:30");
    CHECK(setup.runs.empty());
}

TEST_CASE("QuestPageView: the aliases are folded at first, and open list what each holds, the help line naming it in full")
{
    TestSetup setup;
    setup.scrollToBottom();
    CHECK(test_panel::targetAt(ROW, "section:aliases"));
    CHECK_FALSE(test_panel::targetAt(ROW, "alias:1"));
    test_panel::pointAt(setup.panel, ROW, "section:aliases");
    CHECK(setup.panel.helpLine().text().find(common::pluralText("questPage.aliases.helpFolded", 4, 4)) != std::string::npos);

    setup.pressAt(setup.rowOf("section:aliases").GetCenter());
    drawFrames(setup.panel, 1);
    setup.scrollToBottom();
    for (const auto* key : { "alias:1", "alias:2", "alias:3", "alias:4" }) {
        CHECK(test_panel::targetAt(ROW, key));
    }
    test_panel::pointAt(setup.panel, ROW, "alias:2");
    const auto collection = setup.panel.helpLine().text();
    CHECK(collection.find(common::formatText("questPage.alias.collection.help", 2)) != std::string::npos);
    CHECK(collection.find(common::formatText("questPage.alias.holder", "Jun Long", "0001A4DB", "Fallout4.esm")) != std::string::npos);
    test_panel::pointAt(setup.panel, ROW, "alias:3");
    CHECK(setup.panel.helpLine().text().find(common::text("questPage.alias.holdsNothing")) != std::string::npos);
    test_panel::pointAt(setup.panel, ROW, "alias:4");
    CHECK(setup.panel.helpLine().text().find(common::formatText("questPage.alias.holderMade", "FF001234", "FF001234")) != std::string::npos);
}

TEST_CASE("QuestPageView: a script's lines: its state, its variables, then its properties, a struct's members under it")
{
    test_texts::loadEnglish();
    using f4cf::game::ScriptValue;
    using Kind = ScriptValue::Kind;
    const ScriptValue sturges{ .kind = Kind::Object, .text = "Actor", .owner = { .formId = 0x0001A4D8 }, .ownerName = "Sturges", .ownerPlugin = "Fallout4.esm" };
    const ScriptValue slot{ .kind = Kind::Struct, .text = "MyScript#Slot", .members = { { "index", { .kind = Kind::Whole, .whole = 7 } } }, .size = 1 };
    const auto lines = areas::world::scriptLines({ .name = "MyScript",
        .state = "Waiting",
        .variables = { { .name = "Friend", .property = true, .value = sturges },
            { .name = "count", .value = { .kind = Kind::Whole, .whole = 3 } },
            { .name = "slot", .value = slot },
            { .name = "slots", .value = { .kind = Kind::Array, .size = 4, .elements = { slot, slot } } },
            { .name = "none" },
            { .name = "Holder",
                .property = true,
                .value = { .kind = Kind::Object, .text = "ReferenceAlias", .owner = { .formId = 0x5DEE4, .aliasId = 3 }, .ownerName = "Boss" } } } });
    REQUIRE(lines.size() == 8);
    CHECK(lines[0].value == "Waiting");
    CHECK(lines[1].key == "count");
    CHECK(lines[1].value == "3");
    CHECK(lines[2].value == "MyScript#Slot");
    CHECK(lines[2].note == "1 member");
    CHECK(lines[3].key == "    index");
    CHECK(lines[3].value == "7");
    CHECK(lines[4].value == "4 items: [index = 7], [index = 7], \u2026");
    CHECK(lines[5].value == "None");
    CHECK(lines[6].key == "Friend");
    CHECK(lines[6].value == "Sturges");
    CHECK(lines[6].note == "0001A4D8");
    CHECK(lines[6].help.find("Fallout4.esm") != std::string::npos);
    CHECK(lines[7].value == "Boss");
    CHECK(lines[7].note == "alias 3 of 0005DEE4");
}

TEST_CASE("QuestPageView: what starts a quest: its event, the node that holds it, and the conditions of it and of those above, one with none left out")
{
    test_texts::loadEnglish();
    using f4cf::game::ConditionLine;
    using f4cf::game::ConditionSubject;
    const ConditionLine either{ .function = "GetLevel", .comparison = ">=", .value = { .whole = 5 }, .orNext = true };
    const ConditionLine other{ .function = "IsActor", .comparison = "==", .value = { .whole = 0 }, .subject = ConditionSubject::EventData };
    const auto lines = areas::world::originLines({ .event = "Script Event",
        .starts = { { .event = "Script Event",
            .nodes = { { .formId = 0x249E50, .editorId = "Holder", .quests = 14, .random = true, .conditions = { either, other, other } },
                { .formId = 0x98138, .editorId = "Branch" },
                { .formId = 0x29152, .conditions = { other } } } } } });
    REQUIRE(lines.size() == 7);
    CHECK(lines[0].value == "Script Event");
    CHECK(lines[1].value == "Holder");
    CHECK(lines[1].note == "00249E50, one of 14 quests, at random");
    CHECK(lines[2].key == "    If");
    CHECK(lines[2].value == "GetLevel >= 5");
    CHECK(lines[3].key == "    or");
    CHECK(lines[3].note == common::text("questPage.condition.on.eventData"));
    CHECK(lines[4].key == "    and");
    CHECK(lines[5].value == "00029152");
    CHECK(lines[6].key == "    If");
    CHECK(areas::world::originLines({}).empty());
}

TEST_CASE("QuestPageView: each script folds under its own heading and is read again as the page is drawn; Started by shows for an event's quest")
{
    TestSetup setup(true);
    CHECK_FALSE(test_panel::targetAt(ROW, "section:script:0"));
    CHECK_FALSE(test_panel::targetAt(ROW, "section:origin"));

    setup.progress.state.running = false;
    setup.scripts = { { .name = "MinScript", .variables = { { .name = "count" } } }, { .name = "Empty" } };
    setup.origin = { .event = "Script Event", .starts = { { .event = "Script Event", .nodes = { { .formId = 0x249E50, .quests = 1 } } } } };
    setup.panel.openChild(setup.view, "The Molecular Level");
    drawFrames(setup.panel, 2);
    test_panel::pointAt(setup.panel, ROW, "quest:startStop");
    CHECK(setup.panel.helpLine().text().find(common::formatText("questPage.start.eventNamed", "Script Event")) != std::string::npos);
    setup.scrollToBottom();
    CHECK(test_panel::targetAt(ROW, "section:script:1"));
    CHECK_FALSE(test_panel::targetAt(ROW, "script:0:0"));

    setup.pressAt(setup.rowOf("section:script:0").GetCenter());
    setup.scrollToBottom();
    test_panel::pointAt(setup.panel, ROW, "script:0:0");
    CHECK(setup.panel.helpLine().text().find(common::text("questPage.variable.own.help")) != std::string::npos);
    setup.pressAt(setup.rowOf("section:origin").GetCenter());
    setup.scrollToBottom();
    CHECK(test_panel::targetAt(ROW, "origin:1"));
}

TEST_CASE("QuestPageView: Set sets a stage, a done one too, and Go is disabled where the game keeps no target")
{
    TestSetup setup;
    setup.scrollToBottom();
    setup.pressMain("stage:10");
    CHECK(setup.ran() == areas::world::SET_QUEST_STAGE);
    CHECK(std::get<int>(setup.runs.back().params.at("stage")) == 10);

    setup.panel.openChild(setup.view, "The Molecular Level");
    drawFrames(setup.panel, 2);
    setup.pressMain("quest:target");
    CHECK(setup.ran() == areas::world::GO_TO_QUEST_TARGET);
    setup.runs.clear();
    setup.target.reset();
    drawFrames(setup.panel, 1);
    setup.pressMain("quest:target");
    CHECK(setup.runs.empty());
}

TEST_CASE("QuestPageView: a stage's help line has its log entry in full, or says it has none")
{
    TestSetup setup;
    setup.scrollToBottom();
    test_panel::pointAt(setup.panel, ROW, "stage:30");
    CHECK(setup.panel.helpLine().text().find("Gathering the parts") != std::string::npos);
    test_panel::pointAt(setup.panel, ROW, "stage:40");
    CHECK(setup.panel.helpLine().text().find(common::text("questPage.stage.noLog")) != std::string::npos);
}

TEST_CASE("QuestPageView: Logged stages only lists the stages with a log entry and the current one, and off lists them all again")
{
    TestSetup setup;
    setup.loggedOnly = true;
    setup.progress.state.stage = 20;
    setup.scrollToBottom();
    CHECK(test_panel::targetAt(ROW, "stage:10"));
    CHECK(test_panel::targetAt(ROW, "stage:20"));
    CHECK(test_panel::targetAt(ROW, "stage:30"));
    CHECK_FALSE(test_panel::targetAt(ROW, "stage:40"));

    setup.pressAt(setup.rowOf("questPage.loggedOnly").GetCenter());
    CHECK_FALSE(setup.loggedOnly);
    // the page grew: its bottom is further down once drawn
    setup.scrollToBottom();
    setup.scrollToBottom();
    CHECK(test_panel::targetAt(ROW, "stage:40"));
}

TEST_CASE("QuestPageView: the objectives and the stages fold under their headings, and stay folded while the page is shown again")
{
    TestSetup setup;
    setup.scrollToBottom();
    test_panel::pointAt(setup.panel, ROW, "section:stages");
    CHECK(setup.panel.helpLine().text().find(common::pluralText("questPage.stages.help", 4, 4)) != std::string::npos);
    setup.pressAt(setup.rowOf("section:stages").GetCenter());
    drawFrames(setup.panel, 1);
    CHECK_FALSE(test_panel::targetAt(ROW, "stage:10"));
    setup.pressAt(setup.rowOf("section:objectives").GetCenter());
    drawFrames(setup.panel, 1);
    CHECK_FALSE(test_panel::targetAt(ROW, "objective:10"));

    setup.panel.openChild(setup.view, "The Molecular Level");
    drawFrames(setup.panel, 2);
    CHECK_FALSE(test_panel::targetAt(ROW, "objective:10"));
    CHECK_FALSE(test_panel::targetAt(ROW, "stage:10"));
    setup.scrollToBottom();
    CHECK(test_panel::targetAt(ROW, "section:stages"));
}

TEST_CASE("QuestPageView: no stage of a stopped quest that runs once and has run is set")
{
    TestSetup setup;
    setup.progress.state = { .ranOnce = true };
    setup.scrollToBottom();
    setup.pressMain("stage:40");
    CHECK(setup.runs.empty());
    test_panel::pointAt(setup.panel, ROW, "stage:40");
    CHECK(setup.panel.helpLine().text().find(common::text("questPage.stage.ranOnce")) != std::string::npos);
}
