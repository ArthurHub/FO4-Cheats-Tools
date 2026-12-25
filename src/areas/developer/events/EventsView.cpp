#include "EventsView.h"

#include <algorithm>
#include <array>
#include <format>
#include <vector>

#include <imgui.h>

#include "EventsActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Rows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"
#include "ui/Theme.h"

using cheats_tools::events::EVENT_GROUPS;
using cheats_tools::events::EventGroup;
using cheats_tools::events::EventLine;
using cheats_tools::events::groupId;
using cheats_tools::events::kindId;

namespace
{
    namespace controls = f4cf::imgui::controls;

    constexpr auto TARGET_KEY = "events.targetOnly";
    constexpr auto CLEAR_KEY = "events.clear";

    std::string kindName(const EventLine& line)
    {
        return common::text("events.kind." + std::string(kindId(line.event.kind)));
    }
}

namespace cheats_tools::areas::developer::events
{
    /**
     * The switch, then in the height left, scrolling together, the choices, Clear and the events.
     */
    std::optional<ui::PointedRow> EventsView::draw(const float width, const float height)
    {
        const float top = ImGui::GetCursorPosY();
        auto pointed = drawWatch();
        const float listHeight = (std::max)(height - (ImGui::GetCursorPosY() - top), ImGui::GetFrameHeight());
        ImGui::BeginChild("##events", ImVec2(width, listHeight), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
        const float listWidth = controls::rowWidth();
        for (auto& part : std::array{ drawChoices(listWidth), drawClear(), drawLines(listWidth) }) {
            if (part) {
                pointed = std::move(part);
            }
        }
        ImGui::EndChild();
        return pointed;
    }

    /**
     * Keeps the panel's query, so the page shows only the events it finds, and answers how many of those kept match it.
     */
    std::size_t EventsView::search(const search::SearchQuery& query)
    {
        _query = query;
        return query.empty() ? 0 : static_cast<std::size_t>(std::ranges::count_if(_host.lines(), [this](const EventLine& line) {
            return isFound(line);
        }));
    }

    bool EventsView::isFound(const EventLine& line) const
    {
        return _query.empty() || search::matches(_query, search::FoldedName(kindName(line) + " " + line.about + " " + line.detail));
    }

    std::optional<ui::PointedRow> EventsView::drawWatch()
    {
        const auto name = common::text(std::string("action.") + WATCH);
        const bool on = _host.on();
        const ui::RowFavorite favorite{ .action = WATCH };
        const auto row = ui::drawSwitchRow({ .name = name, .on = on, .key = WATCH, .favorite = &favorite }, _results, [] {
            return common::text(std::string("action.") + WATCH + ".help");
        });
        if (row.pressed) {
            _host.run(WATCH, { { actions::ON_PARAM, !on } }, _results.keeper(WATCH));
        }
        return row.pointed;
    }

    /**
     * What to watch, under a heading that folds and counts the groups on: a switch a group, then Only the target.
     */
    std::optional<ui::PointedRow> EventsView::drawChoices(const float width)
    {
        const auto on = std::ranges::count_if(EVENT_GROUPS, [this](const EventGroup group) {
            return _host.watches(group);
        });
        const auto title = common::text("events.choices");
        std::optional<ui::PointedRow> pointed;
        if (ui::drawFoldingHeading(title, "events", _choicesFolded, common::formatText("events.choices.count", on, EVENT_GROUPS.size()), width)) {
            pointed = ui::PointedRow{ .text = title, .help = common::text(_choicesFolded ? "events.choices.helpFolded" : "events.choices.help") };
        }
        if (_choicesFolded) {
            return pointed;
        }
        const auto drawChoice = [&](const std::string& key, bool value, const std::function<void(bool)>& set) {
            const auto name = common::text(key);
            if (controls::labelledSwitcher(name, value, { .slot = ui::slotWidth(), .key = key })) {
                set(value);
            }
            if (ImGui::IsItemHovered()) {
                pointed = ui::PointedRow{ .text = name, .help = common::text(key + ".help") };
            }
        };
        for (const auto group : EVENT_GROUPS) {
            drawChoice("events.group." + std::string(groupId(group)), _host.watches(group), [&](const bool value) {
                _host.setWatches(group, value);
            });
        }
        drawChoice(TARGET_KEY, _host.targetOnly(), _host.setTargetOnly);
        return pointed;
    }

    /**
     * How many events are listed, with Clear.
     */
    std::optional<ui::PointedRow> EventsView::drawClear()
    {
        const auto count = _host.lines().size();
        const auto label = common::pluralText("events.listed", count, count);
        const auto clearText = common::text(CLEAR_KEY);
        std::size_t noStop = 0;
        const auto row = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = CLEAR_KEY,
                .label = label,
                .buttonText =
                    [&](int) {
                        return clearText;
                    },
                .enabled = count > 0,
                .wholeRow = false },
            noStop,
            _results,
            [](const ui::ActionRowDrawn&) {
                return common::text("events.listed.help");
            });
        if (row.pressed) {
            _host.clear();
        }
        return row.pointed;
    }

    /**
     * The events the search finds, the newest first, only the lines in sight drawn: the kind, whom or what it is about, the
     * rest of it muted, and when it came at the right. With none, why.
     */
    std::optional<ui::PointedRow> EventsView::drawLines(const float width) const
    {
        std::optional<ui::PointedRow> pointed;
        const auto& lines = _host.lines();
        std::vector<const EventLine*> found;
        for (const auto& line : lines) {
            if (isFound(line)) {
                found.push_back(&line);
            }
        }
        if (found.empty()) {
            ui::drawMutedText(common::text(!lines.empty() ? "events.nothingMatches" : _host.on() ? "events.none" : "events.off"), width);
        }
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(found.size()), theme::PROP_ROW);
        while (clipper.Step()) {
            for (int place = clipper.DisplayStart; place < clipper.DisplayEnd; ++place) {
                const auto& line = *found[static_cast<std::size_t>(place)];
                const auto kind = kindName(line);
                const auto note = line.count == 1       ? line.detail
                                  : line.detail.empty() ? common::formatText("events.countedOnly", line.count)
                                                        : common::formatText("events.counted", line.detail, line.count);
                const auto time = _host.timeText(line);
                if (ui::drawPropLine(kind, line.about, width, note, theme::PROP_KEY_WIDTH, { .text = time, .color = ui::colors().muted })) {
                    pointed = ui::PointedRow{ .text = kind, .help = _host.lineHelp(line) };
                }
            }
        }
        ImGui::PopStyleVar();
        return pointed;
    }
}
