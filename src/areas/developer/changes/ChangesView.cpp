#include "ChangesView.h"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include <imgui.h>

#include "ChangesActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "ui/Rows.h"
#include "ui/SectionedListPane.h"

using cheats_tools::changes::CHANGE_SECTION_COUNT;
using cheats_tools::changes::CHANGE_SECTION_IDS;
using cheats_tools::changes::ChangeSection;

namespace
{
    namespace controls = f4cf::imgui::controls;
}

namespace cheats_tools::areas::developer::changes
{
    ChangesView::ChangesView(ChangesHost host)
        : _host(std::move(host))
    {
        _list.toggle(std::string(CHANGE_SECTION_IDS[static_cast<std::size_t>(ChangeSection::ByItself)]));
    }

    /**
     * Mark and Compare, then in the height left, scrolling, the changes in their sections; with none, why. The changes are
     * taken after the two are drawn, as a press runs the action at once and Compare gives other lines.
     */
    std::optional<ui::PointedRow> ChangesView::draw(const float width, const float height)
    {
        const float top = ImGui::GetCursorPosY();
        const auto marked = _host.markedAt();
        auto pointed = drawAction(MARK, marked, true);
        if (auto compare = drawAction(COMPARE, {}, !marked.empty())) {
            pointed = std::move(compare);
        }
        if (const auto revision = _host.revision(); revision != _revision) {
            _revision = revision;
            _list.markStale();
        }
        if (_list.stale()) {
            refresh();
        }
        const auto& lines = _host.lines();
        const auto empty = marked.empty() ? "changes.noMark" : !lines ? "changes.notCompared" : lines->empty() ? "changes.none" : "changes.nothingMatches";
        const float listHeight = (std::max)(height - (ImGui::GetCursorPosY() - top), ImGui::GetFrameHeight());
        auto row = ui::drawSectionedList(_list,
            { .id = "ChangeRows",
                .size = ImVec2(width, listHeight),
                .headingHelp = "changes.section",
                .empty = common::text(empty),
                .drawRow = [&](const std::size_t section, const std::size_t place, float) -> std::optional<ui::PointedRow> {
                    const auto& line = (*lines)[_rows[section][place]];
                    controls::labelledValue(line.name, common::formatText("changes.change", line.before, line.now), { .slot = ui::slotWidth() });
                    if (!ImGui::IsItemHovered()) {
                        return std::nullopt;
                    }
                    return ui::PointedRow{ .text = line.name, .help = line.help };
                } });
        return row ? row : pointed;
    }

    /**
     * Keeps the panel's query, so the page shows only the changes it finds, and answers how many of the last Compare's match.
     */
    std::size_t ChangesView::search(const search::SearchQuery& query)
    {
        _list.setQuery(query);
        return query.empty() ? 0 : find(query).size();
    }

    /**
     * The row of one of the page's two actions, a press anywhere on it running it.
     */
    std::optional<ui::PointedRow> ChangesView::drawAction(const char* id, const std::string& detail, const bool enabled)
    {
        const auto key = std::string("action.") + id;
        const auto row = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = id,
                .label = common::text(key),
                .buttonText =
                    [&key](int) {
                        return common::text(key + ".button");
                    },
                .enabled = enabled,
                .detail = detail },
            _noStop,
            _results,
            [&](const ui::ActionRowDrawn&) {
                return common::text(enabled ? key + ".help" : "changes.noMark");
            });
        if (row.pressed) {
            _host.run(id, {}, _results.keeper(id));
        }
        return row.pointed;
    }

    /**
     * The places of the lines a query finds, by their name and by what they were and are.
     */
    std::vector<std::size_t> ChangesView::find(const search::SearchQuery& query) const
    {
        std::vector<std::size_t> found;
        const auto& lines = _host.lines();
        for (std::size_t place = 0; lines && place < lines->size(); ++place) {
            const auto& line = (*lines)[place];
            if (query.empty() || search::matches(query, search::FoldedName(std::format("{} {} {}", line.name, line.before, line.now)))) {
                found.push_back(place);
            }
        }
        return found;
    }

    /**
     * Takes the lines again, those the query finds, in the sections that have any.
     */
    void ChangesView::refresh()
    {
        std::array<std::vector<std::size_t>, CHANGE_SECTION_COUNT> bySection;
        for (const auto place : find(_list.query())) {
            bySection[static_cast<std::size_t>((*_host.lines())[place].section)].push_back(place);
        }
        std::vector<ui::ListSection> sections;
        _rows.clear();
        for (std::size_t section = 0; section < CHANGE_SECTION_COUNT; ++section) {
            auto& rows = bySection[section];
            if (!rows.empty()) {
                const std::string id(CHANGE_SECTION_IDS[section]);
                sections.push_back({ .id = id, .name = common::text("changes.section." + id), .count = rows.size(), .rows = rows.size() });
                _rows.push_back(std::move(rows));
            }
        }
        _list.setSections(std::move(sections), ui::Headings::Folding);
    }
}
