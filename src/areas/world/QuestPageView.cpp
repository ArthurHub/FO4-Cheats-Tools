#include "QuestPageView.h"

#include <algorithm>
#include <format>
#include <utility>

#include "QuestActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Marks.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"

using cheats_tools::world::ObjectiveState;
using cheats_tools::world::QuestProgress;
using cheats_tools::world::QuestState;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::colors;
    using cheats_tools::ui::look;

    // the keys of the page's rows that are not a stage's or an objective's: their targets
    constexpr auto TARGET_KEY = "quest:target";
    constexpr auto START_STOP_KEY = "quest:startStop";
    constexpr auto COMPLETE_RESET_KEY = "quest:completeReset";
    constexpr auto CONDITIONS_KEY = "quest:conditions";

    // how often the scripts are read again while the page is drawn, in seconds
    constexpr double SCRIPTS_EVERY = 0.5;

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

    /**
     * A text as a sentence, a full stop added where it ends with none (a log entry often has none), so another can
     * follow it.
     */
    std::string sentence(const std::string& text)
    {
        if (text.empty() || std::string_view(".!?\"'").find(text.back()) != std::string_view::npos) {
            return text;
        }
        return text + ".";
    }

    /**
     * A folding heading of the page, as a list's section: its title, its count muted at its right, folded or open by a
     * press (the `section:<id>` target), the help line saying how many it holds, `count`, from `helpKey`'s plural
     * `.help` or `.helpFolded` (`questPage.stages.help.other`).
     */
    std::optional<cheats_tools::ui::PointedRow> foldingHeading(const std::string& title, const std::string& id, bool& folded, const std::string& countText,
        const std::string& helpKey, const std::size_t count, const float width)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const auto row = controls::addFoldingRow(("##" + id).c_str(), folded);
        if (row.pressed) {
            controls::get().pulse();
        }
        if (row.shown) {
            const std::array counts{ controls::MarkedCount{ .mark = controls::CountMark::None, .text = countText, .color = colors().muted } };
            controls::drawFoldingHeading(title, pos, width, folded, counts);
            controls::targets().add(controls::target::ROW, "section:" + id, ImRect(pos, ImVec2(pos.x + width, pos.y + look().controlHeight)));
        }
        if (!row.pointed) {
            return std::nullopt;
        }
        return cheats_tools::ui::PointedRow{ .text = title, .help = common::pluralText(helpKey + (folded ? ".helpFolded" : ".help"), count, count) };
    }
}

namespace cheats_tools::areas::world
{
    /**
     * Read-only lines at the cursor as the design's table, nothing between them and a gap after, each a `row` target of
     * `key` and its place. The row pointed at, with its help.
     */
    static std::optional<ui::PointedRow> drawLines(const std::vector<QuestLine>& lines, const std::string& key, const float width, const float keyWidth)
    {
        std::optional<ui::PointedRow> pointed;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        for (std::size_t place = 0; place < lines.size(); ++place) {
            const auto& line = lines[place];
            const auto pos = ImGui::GetCursorScreenPos();
            if (ui::drawPropLine(line.key, line.value, width, line.note, keyWidth)) {
                pointed = ui::PointedRow{ .text = line.key.substr((std::min)(line.key.find_first_not_of(' '), line.key.size())), .help = line.help };
            }
            controls::targets().add(controls::target::ROW, std::format("{}:{}", key, place), ImRect(pos, ImVec2(pos.x + width, ImGui::GetItemRectMax().y)));
        }
        ImGui::Dummy(ImVec2(width, ui::look().space2));
        ImGui::PopStyleVar();
        return pointed;
    }

    /**
     * The quest the page shows, as a quest's Open picks it; its log entries are read as the page is shown.
     */
    void QuestPageView::setQuest(QuestFacts facts)
    {
        _facts = std::move(facts);
        _logs.clear();
        _scripts.clear();
        _event.clear();
        _originLines.clear();
        _results.clear();
    }

    /**
     * The page is shown: the stages' log entries are read once, as the game builds each from its record, and what starts
     * the quest, as it walks the Story Manager's nodes; its scripts as it draws.
     */
    void QuestPageView::shown(bool)
    {
        _logs = _host.logs ? _host.logs(_facts.formId) : std::vector<cheats_tools::world::StageLog>{};
        _hasConditions = _host.hasConditions && _host.hasConditions(_facts.formId);
        const auto origin = _host.origin ? _host.origin(_facts.formId) : QuestOrigin{};
        _event = !origin.event.empty() || origin.starts.empty() ? origin.event : origin.starts.front().event;
        _originLines = originLines(origin);
        _scriptsAt = 0.0;
    }

    /**
     * The whole page, read from the game as it draws: the quest's table, Quest target, Start or stop and Complete or
     * reset, then its objectives, its aliases, its scripts, what starts it and its stages, each under its heading. A quest the game no longer has says so.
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
        keep(drawConditions());
        keep(drawObjectives(*progress, width));
        keep(drawAliases(*progress, width));
        readScripts();
        keep(drawScripts(width));
        keep(drawOrigin(width));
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
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        for (const auto& [key, value] : lines) {
            const auto label = common::text(key);
            if (ui::drawPropLine(label, value, width)) {
                pointed = ui::PointedRow{ .text = label, .help = common::text(std::string(key) + ".help") };
            }
        }
        // the rows after the table stand a gap below it, as a row below a row
        ImGui::Dummy(ImVec2(width, ui::look().space2));
        ImGui::PopStyleVar();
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
                .mark = _results.mark(TARGET_KEY),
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
     * Conditions, whose Open shows whether each holds now on a page of their own; disabled for a quest with none.
     */
    std::optional<ui::PointedRow> QuestPageView::drawConditions() const
    {
        const auto label = common::text("questPage.conditions");
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = CONDITIONS_KEY,
                .label = label,
                .buttonText =
                    [](int) {
                        return common::text("conditions.open");
                    },
                .enabled = _hasConditions,
                .wholeRow = false },
            stop);
        if (drawn.pressed) {
            _host.openConditions(_facts.formId, _facts.name);
        }
        if (!drawn.hovered) {
            return std::nullopt;
        }
        return ui::PointedRow{ .text = label, .help = common::text(_hasConditions ? "questPage.conditions.help" : "questPage.conditions.none") };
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
                    .mark = _results.mark(START_STOP_KEY),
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
                    why = joined(why, _event.empty() ? common::text("questPage.start.event") : common::formatText("questPage.start.eventNamed", _event));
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
                    .mark = _results.mark(COMPLETE_RESET_KEY),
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
     * The quest's objectives under a folding heading with their count: those it shows in its order, then those it has
     * not shown yet. Each the text with its aliases filled in and its state as a tag; a shown one with Fail then
     * Complete, a hidden one with Show, all at once with no question. The buttons are disabled, the row still read in
     * full, on one completed or failed, and while the quest does not run, where the game changes none.
     */
    std::optional<ui::PointedRow> QuestPageView::drawObjectives(const QuestProgress& progress, const float width)
    {
        const auto count = progress.objectives.size();
        auto pointed = foldingHeading(common::text("questPage.objectives"), "objectives", _objectivesFolded, std::to_string(count), "questPage.objectives", count, width);
        if (_objectivesFolded) {
            return pointed;
        }
        if (progress.objectives.empty()) {
            ui::drawMutedText(common::text("questPage.objectives.none"), width);
            return pointed;
        }
        const auto complete = buttonOf(COMPLETE_OBJECTIVE);
        const auto fail = buttonOf(FAIL_OBJECTIVE);
        const auto show = buttonOf(SHOW_OBJECTIVE);
        for (const auto& objective : progress.objectives) {
            const auto key = std::format("objective:{}", objective.index);
            const bool hidden = objective.state == ObjectiveState::Hidden;
            const auto tagKey = objective.state == ObjectiveState::Completed ? "questPage.tag.completed"
                                : objective.state == ObjectiveState::Failed  ? "questPage.tag.failed"
                                : hidden                                     ? "questPage.tag.hidden"
                                                                             : "questPage.tag.shown";
            const auto tag = common::text(tagKey);
            const bool open = objective.state == ObjectiveState::Shown || hidden;
            const bool settable = open && progress.state.running;
            const auto text = objective.text.empty() ? std::format("{}", objective.index) : objective.text;
            const auto& mainText = hidden ? show : complete;
            std::size_t stop = 0;
            const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
                { .key = key,
                    .label = text,
                    .buttonText =
                        [&mainText](int) {
                            return mainText;
                        },
                    .mark = _results.mark(key),
                    .tag = tag,
                    .secondText = hidden ? std::string_view() : std::string_view(fail),
                    .mainDisabled = !settable,
                    .secondDisabled = !settable,
                    .wholeRow = false },
                stop);
            auto params = questParams();
            params["objective"] = static_cast<int>(objective.index);
            if (drawn.pressed) {
                run(key, hidden ? SHOW_OBJECTIVE : COMPLETE_OBJECTIVE, params);
            }
            if (drawn.second) {
                run(key, FAIL_OBJECTIVE, params);
            }
            auto help = common::text(hidden ? "questPage.objective.hidden.help" : "questPage.objective.help");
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
     * What an alias holds, as its line writes it: a name and its form ID ("Piper (00002F1E)"), the form ID alone where
     * it has no name.
     */
    std::string holderText(const cheats_tools::world::AliasHolder& holder)
    {
        const auto formId = std::format("{:08X}", holder.formId);
        return holder.name.empty() ? formId : std::format("{} ({})", holder.name, formId);
    }

    /**
     * The quest's aliases in its order under a folding heading with their count, folded at first: each a read-only
     * line, its name and what it holds now (a reference, a location, or a collection's count and names), Empty where it
     * holds nothing. The help line names its kind and ID and each thing it holds in full, with its plugin.
     */
    std::optional<ui::PointedRow> QuestPageView::drawAliases(const QuestProgress& progress, const float width)
    {
        using cheats_tools::world::AliasKind;
        const auto count = progress.aliases.size();
        auto pointed = foldingHeading(common::text("questPage.aliases"), "aliases", _aliasesFolded, std::to_string(count), "questPage.aliases", count, width);
        if (_aliasesFolded) {
            return pointed;
        }
        if (progress.aliases.empty()) {
            ui::drawMutedText(common::text("questPage.aliases.none"), width);
            return pointed;
        }
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        for (const auto& alias : progress.aliases) {
            const auto name = alias.name.empty() ? common::formatText("questPage.alias.unnamed", alias.id) : alias.name;
            std::string value;
            std::string holds;
            for (const auto& holder : alias.holds) {
                value += (value.empty() ? "" : ", ") + (alias.kind == AliasKind::Collection && !holder.name.empty() ? holder.name : holderText(holder));
                const auto formId = std::format("{:08X}", holder.formId);
                const auto shown = holder.name.empty() ? formId : holder.name;
                const auto full = holder.plugin.empty() ? common::formatText("questPage.alias.holderMade", shown, formId)
                                                        : common::formatText("questPage.alias.holder", shown, formId, holder.plugin);
                holds += (holds.empty() ? "" : "; ") + full;
            }
            if (alias.holds.empty()) {
                value = common::text("questPage.alias.empty");
            } else if (alias.kind == AliasKind::Collection) {
                value = common::pluralText("questPage.alias.references", alias.holds.size(), alias.holds.size()) + ": " + value;
            }
            const auto pos = ImGui::GetCursorScreenPos();
            const bool hovered = ui::drawPropLine(name, value, width);
            controls::targets().add(controls::target::ROW, std::format("alias:{}", alias.id), ImRect(pos, ImVec2(pos.x + width, ImGui::GetItemRectMax().y)));
            if (hovered) {
                const auto kindKey = alias.kind == AliasKind::Location     ? "questPage.alias.location.help"
                                     : alias.kind == AliasKind::Collection ? "questPage.alias.collection.help"
                                                                           : "questPage.alias.reference.help";
                const auto held = holds.empty() ? common::text("questPage.alias.holdsNothing") : common::formatText("questPage.alias.holds", holds);
                pointed = ui::PointedRow{ .text = name, .help = joined(common::formatText(kindKey, alias.id), held) };
            }
        }
        // the heading after the lines stands a gap below them, as after a row
        ImGui::Dummy(ImVec2(width, ui::look().space2));
        ImGui::PopStyleVar();
        return pointed;
    }

    /**
     * Reads the quest's scripts again where half a second passed since the last time, as a script may have hundreds of
     * variables, and one changes seldom.
     */
    void QuestPageView::readScripts()
    {
        const auto now = ImGui::GetTime();
        if (!_host.scripts || now < _scriptsAt) {
            return;
        }
        _scriptsAt = now + SCRIPTS_EVERY;
        _scripts.clear();
        for (const auto& script : _host.scripts(_facts.formId)) {
            _scripts.push_back({ .name = script.name, .lines = scriptLines(script) });
        }
    }

    /**
     * Each script of the quest under a folding heading of its own with its count of lines, folded at first: its state, its
     * variables, then its properties, read-only, with their values now.
     */
    std::optional<ui::PointedRow> QuestPageView::drawScripts(const float width)
    {
        std::optional<ui::PointedRow> pointed;
        for (std::size_t place = 0; place < _scripts.size(); ++place) {
            const auto& [name, lines] = _scripts[place];
            auto& folded = _scriptsFolded.try_emplace(name, true).first->second;
            const auto key = std::format("script:{}", place);
            if (auto row = foldingHeading(common::formatText("questPage.script", name), key, folded, std::to_string(lines.size()), "questPage.script", lines.size(), width)) {
                pointed = std::move(row);
            }
            if (folded) {
                continue;
            }
            if (lines.empty()) {
                ui::drawMutedText(common::text("questPage.script.empty"), width);
            } else if (auto row = drawLines(lines, key, width, theme::PROP_KEY_WIDE)) {
                pointed = std::move(row);
            }
        }
        return pointed;
    }

    /**
     * What starts a quest that starts on its event, under a folding heading with the event's name, folded at first: the
     * event, and the Story Manager's nodes that hold the quest with their conditions. Nothing for another quest.
     */
    std::optional<ui::PointedRow> QuestPageView::drawOrigin(const float width)
    {
        if (_originLines.empty()) {
            return std::nullopt;
        }
        auto pointed = foldingHeading(common::text("questPage.origin"), "origin", _originFolded, _event, "questPage.origin", _originLines.size(), width);
        if (!_originFolded) {
            if (auto row = drawLines(_originLines, "origin", width, theme::PROP_KEY_WIDTH)) {
                pointed = std::move(row);
            }
        }
        return pointed;
    }

    /**
     * The quest's stages by index under a folding heading with their count ("12 of 48" while some are left out), Logged
     * stages only first, then the stages it lists: those with a log entry and the current one, or every one. Each the index
     * and its first log entry ("30 · Gathering the parts"), the index alone where it has none, the Now tag on the
     * current stage and Done on a done one, and Set, destructive, which asks first and stays enabled on a done stage;
     * disabled on every stage of a stopped quest that runs once and has run, which the game does not start again. The
     * help line has the log entry in full.
     */
    std::optional<ui::PointedRow> QuestPageView::drawStages(const QuestProgress& progress, const float width)
    {
        const bool every = !_host.loggedOnly || !_host.loggedOnly();
        const auto hasLog = [this](const std::uint16_t index) {
            return std::ranges::find(_logs, index, &cheats_tools::world::StageLog::index) != _logs.end();
        };
        const auto isCurrent = [&progress](const std::uint16_t index) {
            return progress.state.running && progress.state.stage == index;
        };
        std::vector<cheats_tools::world::QuestStage> listed;
        for (const auto& stage : progress.stages) {
            if (every || hasLog(stage.index) || isCurrent(stage.index)) {
                listed.push_back(stage);
            }
        }
        const auto total = progress.stages.size();
        const auto countText = listed.size() == total ? std::to_string(total) : common::formatText("questPage.stages.count", listed.size(), total);
        auto pointed = foldingHeading(common::text("questPage.stages"), "stages", _stagesFolded, countText, "questPage.stages", listed.size(), width);
        if (_stagesFolded) {
            return pointed;
        }
        if (progress.stages.empty()) {
            ui::drawMutedText(common::text("questPage.stages.none"), width);
            return pointed;
        }
        if (auto row = drawLoggedOnly()) {
            pointed = std::move(row);
        }
        if (listed.empty()) {
            ui::drawMutedText(common::text("questPage.stages.noneWithLog"), width);
            return pointed;
        }
        const bool settable = progress.state.running || !progress.state.ranOnce;
        const auto set = buttonOf(SET_QUEST_STAGE);
        const auto now = common::text("questPage.tag.now");
        const auto done = common::text("questPage.tag.done");
        for (const auto& stage : listed) {
            const auto key = std::format("stage:{}", stage.index);
            const auto log = std::ranges::find(_logs, stage.index, &cheats_tools::world::StageLog::index);
            const bool logged = log != _logs.end();
            const auto label = logged ? std::format("{} \xC2\xB7 {}", stage.index, log->text) : std::format("{}", stage.index);
            const bool current = isCurrent(stage.index);
            std::size_t stop = 0;
            const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
                { .key = key,
                    .label = label,
                    .buttonText =
                        [&set](int) {
                            return set;
                        },
                    .tone = controls::Tone::Error,
                    .enabled = settable,
                    .mark = _results.mark(key),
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
            const auto entry = logged ? sentence(log->text) : common::text("questPage.stage.noLog");
            const auto why = settable ? common::text("questPage.stage.help") : common::text("questPage.stage.ranOnce");
            follow(key, drawn, pointed, { .text = common::formatText("questPage.stage.name", stage.index), .help = joined(entry, why) });
        }
        return pointed;
    }

    /**
     * Logged stages only, a switch over the stages for the session through the host, as the list's options; on, the
     * stages list those with a log entry and the current one, off every one.
     */
    std::optional<ui::PointedRow> QuestPageView::drawLoggedOnly()
    {
        if (!_host.loggedOnly || !_host.setLoggedOnly) {
            return std::nullopt;
        }
        constexpr auto KEY = "questPage.loggedOnly";
        const auto label = common::text(KEY);
        const auto offText = common::text("row.off");
        const auto onText = common::text("row.on");
        bool loggedOnly = _host.loggedOnly();
        if (controls::labelledSwitcher(label, loggedOnly, { .slot = ui::slotWidth(), .key = KEY }, offText.c_str(), onText.c_str())) {
            _host.setLoggedOnly(loggedOnly);
        }
        if (ImGui::IsItemHovered()) {
            return ui::PointedRow{ .text = label, .help = common::text(std::string(KEY) + ".help") };
        }
        return std::nullopt;
    }

    /**
     * Runs a row's action through the host, as a press does: a destructive one asks first. The row keeps its result
     * and its mark until it is read.
     */
    void QuestPageView::run(const std::string& key, const std::string& actionId, actions::ParamValues params)
    {
        _host.run(actionId, params, _results.keeper(key));
    }

    /**
     * What a drawn row tells the help line: its row, its result where it has the last one.
     */
    void QuestPageView::follow(const std::string& key, const ui::ActionRowDrawn& drawn, std::optional<ui::PointedRow>& pointed, ui::PointedRow row)
    {
        _results.follow(key, drawn.hovered);
        if (!drawn.hovered) {
            return;
        }
        _results.tell(key, row);
        pointed = std::move(row);
    }
}
