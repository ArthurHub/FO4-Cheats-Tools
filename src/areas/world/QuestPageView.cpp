#include "QuestPageView.h"

#include <algorithm>
#include <format>
#include <utility>

#include "QuestActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Marks.h"
#include "core/imgui/controls/Rows.h"
#include "ui/ActionRows.h"
#include "ui/Rows.h"

using cheats_tools::world::ObjectiveState;
using cheats_tools::world::QuestProgress;
using cheats_tools::world::QuestState;

namespace
{
    namespace controls = f4cf::imgui::controls;

    // the keys of the page's rows that are not a stage's or an objective's: their targets
    constexpr auto TARGET_KEY = "quest:target";
    constexpr auto START_STOP_KEY = "quest:startStop";
    constexpr auto COMPLETE_RESET_KEY = "quest:completeReset";

    /**
     * An action's button text, its strings' `.button`.
     */
    std::string buttonOf(const std::string_view actionId)
    {
        return common::text("action." + std::string(actionId) + ".button");
    }

    /**
     * An action's help, its strings' `.help`.
     */
    std::string helpOf(const std::string_view actionId)
    {
        return common::text("action." + std::string(actionId) + ".help");
    }

    /**
     * Two texts as one sentence after another, either left out where empty.
     */
    std::string joined(const std::string& first, const std::string& second)
    {
        return first.empty() ? second : second.empty() ? first : first + " " + second;
    }
}

namespace cheats_tools::areas::world
{
    /**
     * The quest the page shows, as a quest's Open picks it; its log entries are read as the page is shown.
     */
    void QuestPageView::setQuest(QuestFacts facts)
    {
        _facts = std::move(facts);
        _logs.clear();
        _resultKey.clear();
    }

    /**
     * The page is shown: the stages' log entries are read once, as the game builds each from its record.
     */
    void QuestPageView::shown(bool)
    {
        _logs = _host.logs ? _host.logs(_facts.formId) : std::vector<cheats_tools::world::StageLog>{};
    }

    /**
     * The whole page, read from the game as it draws: the quest's table, Quest target, Start or stop and Complete or
     * reset, then its objectives and its stages, each under its heading. A quest the game no longer has says so.
     */
    std::optional<ui::PointedRow> QuestPageView::draw(const float width, float)
    {
        const auto progress = _host.progress ? _host.progress(_facts.formId) : std::nullopt;
        if (!progress) {
            ui::drawMutedText(common::text("questPage.gone"), width);
            return std::nullopt;
        }
        std::optional<ui::PointedRow> pointed;
        const auto keep = [&pointed](std::optional<ui::PointedRow> row) {
            if (row) {
                pointed = std::move(row);
            }
        };
        keep(drawTable(progress->state, width));
        keep(drawTarget());
        keep(drawLifecycle(progress->state));
        keep(drawObjectives(*progress, width));
        keep(drawStages(*progress, width));
        return pointed;
    }

    /**
     * The quest as the actions take it: its plugin and its form ID within it.
     */
    actions::ParamValues QuestPageView::questParams() const
    {
        return { { "quest", actions::FormRef{ .plugin = _facts.plugin, .localId = _facts.localId } } };
    }

    /**
     * The quest's status as the table says it: running at its stage (shown in the Pip-Boy or not), completed (still
     * running at its stage, or not), failed, or not running.
     */
    std::string QuestPageView::statusText(const QuestState& state) const
    {
        if (state.failed) {
            return common::text("questPage.status.failed");
        }
        if (state.completed) {
            return state.running ? common::formatText("questPage.status.completedRunning", state.stage) : common::text("questPage.status.completed");
        }
        if (!state.running) {
            return common::text("questPage.status.notRunning");
        }
        return common::formatText(state.shown ? "questPage.status.running" : "questPage.status.runningNotShown", state.stage);
    }

    /**
     * The quest's type as the Type list names it.
     */
    std::string QuestPageView::typeName() const
    {
        const auto id = cheats_tools::world::questTypeId(_facts.type);
        return id.empty() ? common::formatText("quest.type.number", _facts.type) : common::text("quest.type." + std::string(id));
    }

    /**
     * The quest, read-only, as the design's table of lines (`ui::drawPropLine`): Status, Type, Plugin, Form ID (eight hex
     * digits) and Editor ID, under its heading.
     */
    std::optional<ui::PointedRow> QuestPageView::drawTable(const QuestState& state, const float width)
    {
        controls::sectionHeading(common::text("questPage.quest"), ImGui::GetCursorScreenPos().x + width);
        const std::array<std::pair<const char*, std::string>, 5> lines{ { { "questPage.status", statusText(state) },
            { "questPage.type", typeName() },
            { "questPage.plugin", _facts.plugin },
            { "questPage.formId", std::format("{:08X}", _facts.formId) },
            { "questPage.editorId", _facts.editorId } } };
        std::optional<ui::PointedRow> pointed;
        for (const auto& [key, value] : lines) {
            const auto label = common::text(key);
            if (ui::drawPropLine(label, value, width)) {
                pointed = ui::PointedRow{ .text = label, .help = common::text(std::string(key) + ".help") };
            }
        }
        // the rows after the table stand a gap below it, as a row below a row
        ImGui::Dummy(ImVec2(width, ui::look().space2));
        return pointed;
    }

    /**
     * Quest target with Go, which moves the player to where the compass points for the quest and minimizes the panel;
     * disabled where the game keeps no target for it, the help line saying so, else naming the place.
     */
    std::optional<ui::PointedRow> QuestPageView::drawTarget()
    {
        const auto place = _host.target ? _host.target(_facts.formId) : std::nullopt;
        const auto label = common::text("questPage.target");
        const auto button = buttonOf(GO_TO_QUEST_TARGET);
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = TARGET_KEY,
                .label = label,
                .buttonText =
                    [&button](int) {
                        return button;
                    },
                .enabled = place.has_value(),
                .mark = _resultKey == TARGET_KEY ? _result.mark() : controls::Mark::None,
                .wholeRow = false },
            stop);
        if (drawn.pressed) {
            run(TARGET_KEY, GO_TO_QUEST_TARGET, questParams());
        }
        std::optional<ui::PointedRow> pointed;
        const auto help = !place           ? common::text("questPage.target.none")
                          : place->empty() ? common::text("questPage.target.helpNoPlace")
                                           : common::formatText("questPage.target.help", *place);
        follow(TARGET_KEY, drawn, pointed, { .text = label, .help = help });
        return pointed;
    }

    /**
     * Start or stop, one row: Stop, then Start, the one that does not apply disabled (Start while it runs, and for a
     * quest that starts on its event alone or runs once and has run; Stop while it does not). Complete or reset: Reset,
     * then Complete, disabled on a quest completed already. All four destructive, in the error tone, each asking first.
     */
    std::optional<ui::PointedRow> QuestPageView::drawLifecycle(const QuestState& state)
    {
        std::optional<ui::PointedRow> pointed;
        {
            const auto label = common::text("questPage.startStop");
            const auto start = buttonOf(START_QUEST);
            const auto stopText = buttonOf(STOP_QUEST);
            const bool canStart = !state.running && !_facts.event && !state.ranOnce;
            const bool canStop = state.running;
            std::size_t stop = 0;
            const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
                { .key = START_STOP_KEY,
                    .label = label,
                    .buttonText =
                        [&start](int) {
                            return start;
                        },
                    .tone = controls::Tone::Error,
                    .enabled = canStart || canStop,
                    .mark = _resultKey == START_STOP_KEY ? _result.mark() : controls::Mark::None,
                    .secondText = stopText,
                    .mainDisabled = !canStart && canStop,
                    .secondDisabled = !canStop && canStart,
                    .wholeRow = false },
                stop);
            if (drawn.pressed) {
                run(START_STOP_KEY, START_QUEST, questParams());
            }
            if (drawn.second) {
                run(START_STOP_KEY, STOP_QUEST, questParams());
            }
            std::string why;
            if (drawn.onSecond) {
                why = joined(helpOf(STOP_QUEST), canStop ? std::string() : common::text("questPage.stop.notRunning"));
            } else {
                why = helpOf(START_QUEST);
                if (state.running) {
                    why = joined(why, common::text("questPage.start.running"));
                } else if (_facts.event) {
                    why = joined(why, common::text("questPage.start.event"));
                } else if (state.ranOnce) {
                    why = joined(why, common::text("questPage.start.ranOnce"));
                }
            }
            follow(START_STOP_KEY, drawn, pointed, { .text = label, .help = why });
        }
        {
            const auto label = common::text("questPage.completeReset");
            const auto complete = buttonOf(COMPLETE_QUEST);
            const auto reset = buttonOf(RESET_QUEST);
            std::size_t stop = 0;
            const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
                { .key = COMPLETE_RESET_KEY,
                    .label = label,
                    .buttonText =
                        [&complete](int) {
                            return complete;
                        },
                    .tone = controls::Tone::Error,
                    .mark = _resultKey == COMPLETE_RESET_KEY ? _result.mark() : controls::Mark::None,
                    .secondText = reset,
                    .mainDisabled = state.completed,
                    .wholeRow = false },
                stop);
            if (drawn.pressed) {
                run(COMPLETE_RESET_KEY, COMPLETE_QUEST, questParams());
            }
            if (drawn.second) {
                run(COMPLETE_RESET_KEY, RESET_QUEST, questParams());
            }
            const auto why = drawn.onSecond    ? helpOf(RESET_QUEST)
                             : state.completed ? joined(helpOf(COMPLETE_QUEST), common::text("questPage.complete.already"))
                                               : helpOf(COMPLETE_QUEST);
            follow(COMPLETE_RESET_KEY, drawn, pointed, { .text = label, .help = why });
        }
        return pointed;
    }

    /**
     * The objectives the quest shows, in its order: the text with its aliases filled in, its state as a tag, and Fail
     * then Complete, at once with no question; both disabled on one completed or failed, and while the quest does not
     * run, where the game changes none.
     */
    std::optional<ui::PointedRow> QuestPageView::drawObjectives(const QuestProgress& progress, const float width)
    {
        controls::sectionHeading(common::text("questPage.objectives"), ImGui::GetCursorScreenPos().x + width);
        if (progress.objectives.empty()) {
            ui::drawMutedText(common::text("questPage.objectives.none"), width);
            return std::nullopt;
        }
        std::optional<ui::PointedRow> pointed;
        const auto complete = buttonOf(COMPLETE_OBJECTIVE);
        const auto fail = buttonOf(FAIL_OBJECTIVE);
        for (const auto& objective : progress.objectives) {
            const auto key = std::format("objective:{}", objective.index);
            const auto tagKey = objective.state == ObjectiveState::Completed ? "questPage.tag.completed"
                                : objective.state == ObjectiveState::Failed  ? "questPage.tag.failed"
                                                                             : "questPage.tag.shown";
            const auto tag = common::text(tagKey);
            const bool open = objective.state == ObjectiveState::Shown;
            const auto text = objective.text.empty() ? std::format("{}", objective.index) : objective.text;
            std::size_t stop = 0;
            const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
                { .key = key,
                    .label = text,
                    .buttonText =
                        [&complete](int) {
                            return complete;
                        },
                    .enabled = open && progress.state.running,
                    .mark = _resultKey == key ? _result.mark() : controls::Mark::None,
                    .tag = tag,
                    .secondText = fail,
                    .wholeRow = false },
                stop);
            auto params = questParams();
            params["objective"] = static_cast<int>(objective.index);
            if (drawn.pressed) {
                run(key, COMPLETE_OBJECTIVE, params);
            }
            if (drawn.second) {
                run(key, FAIL_OBJECTIVE, params);
            }
            auto help = common::text("questPage.objective.help");
            if (!open) {
                help = joined(help, common::text("questPage.objective.done"));
            } else if (!progress.state.running) {
                help = joined(help, common::text("questPage.objective.notRunning"));
            }
            follow(key, drawn, pointed, { .text = text, .help = help });
        }
        return pointed;
    }

    /**
     * The quest's stages by index: the index and its first log entry ("30 · Gathering the parts"), the index alone where
     * it has none, the Now tag on the current stage and Done on a done one, and Set, destructive, which asks first and
     * stays enabled on a done stage. The help line has the log entry in full.
     */
    std::optional<ui::PointedRow> QuestPageView::drawStages(const QuestProgress& progress, const float width)
    {
        controls::sectionHeading(common::text("questPage.stages"), ImGui::GetCursorScreenPos().x + width);
        if (progress.stages.empty()) {
            ui::drawMutedText(common::text("questPage.stages.none"), width);
            return std::nullopt;
        }
        std::optional<ui::PointedRow> pointed;
        const auto set = buttonOf(SET_QUEST_STAGE);
        const auto now = common::text("questPage.tag.now");
        const auto done = common::text("questPage.tag.done");
        for (const auto& stage : progress.stages) {
            const auto key = std::format("stage:{}", stage.index);
            const auto log = std::ranges::find(_logs, stage.index, &cheats_tools::world::StageLog::index);
            const bool hasLog = log != _logs.end();
            const auto label = hasLog ? std::format("{} \xC2\xB7 {}", stage.index, log->text) : std::format("{}", stage.index);
            const bool current = progress.state.running && progress.state.stage == stage.index;
            std::size_t stop = 0;
            const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
                { .key = key,
                    .label = label,
                    .buttonText =
                        [&set](int) {
                            return set;
                        },
                    .tone = controls::Tone::Error,
                    .mark = _resultKey == key ? _result.mark() : controls::Mark::None,
                    .tag = current      ? std::string_view(now)
                           : stage.done ? std::string_view(done)
                                        : std::string_view(),
                    .wholeRow = false },
                stop);
            if (drawn.pressed) {
                auto params = questParams();
                params["stage"] = static_cast<int>(stage.index);
                run(key, SET_QUEST_STAGE, params);
            }
            const auto entry = hasLog ? log->text : common::text("questPage.stage.noLog");
            follow(key, drawn, pointed, { .text = common::formatText("questPage.stage.name", stage.index), .help = joined(entry, common::text("questPage.stage.help")) });
        }
        return pointed;
    }

    /**
     * Runs a row's action through the host, as a press does: a destructive one asks first. The row keeps its result
     * and its mark until it is read.
     */
    void QuestPageView::run(const std::string& key, const std::string& actionId, actions::ParamValues params)
    {
        _host.run(actionId, params, [this, key](const actions::ActionResult& result) {
            _resultKey = key;
            _result.set(result);
        });
    }

    /**
     * What a drawn row tells the help line: its row, its result where it has the last one.
     */
    void QuestPageView::follow(const std::string& key, const ui::ActionRowDrawn& drawn, std::optional<ui::PointedRow>& pointed, ui::PointedRow row)
    {
        if (_resultKey == key) {
            _result.follow(drawn.hovered);
        }
        if (!drawn.hovered) {
            return;
        }
        if (_resultKey == key) {
            _result.tell(row);
        }
        pointed = std::move(row);
    }
}
