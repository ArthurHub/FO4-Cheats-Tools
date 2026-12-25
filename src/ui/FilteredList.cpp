#include "FilteredList.h"

#include <algorithm>
#include <array>
#include <utility>

#include <imgui_internal.h>

#include "ActionRows.h"
#include "Drawing.h"
#include "Rows.h"
#include "SectionedListPane.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Choices.h"
#include "core/imgui/controls/Frames.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"
#include "core/imgui/controls/Text.h"

namespace cheats_tools::ui
{
    /**
     * A choice of the options at the places given, its texts by place, the one of the chosen place chosen. Picking an
     * option gives its place to `pick`.
     */
    FilterChoice placedChoice(const char* key, const std::size_t chosen, const PlacedOptions& options, std::string help, std::function<void(std::size_t place)> pick)
    {
        FilterChoice choice{ .key = key, .chosen = options.places.size(), .help = std::move(help) };
        for (const auto place : options.places) {
            if (place == chosen) {
                choice.chosen = choice.names.size();
            }
            if (options.ruleAfter && place == *options.ruleAfter) {
                choice.ruleAfter = choice.names.size();
            }
            choice.names.emplace_back(options.names[place]);
            choice.counts.emplace_back(place < options.counts.size() ? options.counts[place] : std::string_view());
            if (!options.leads.empty()) {
                choice.leads.emplace_back(place < options.leads.size() ? options.leads[place] : std::string_view());
            }
        }
        choice.pick = [places = std::vector(options.places.begin(), options.places.end()), pick = std::move(pick)](const std::size_t option) {
            pick(places[option]);
        };
        return choice;
    }

    /**
     * Whether the frame's draw takes the rows again before it draws them: a filter or the query changed, or the rows
     * are of another index or revision. False before the index is read.
     */
    bool FilteredList::takesRowsAgain(const FilteredFrame& frame) const
    {
        return frame.index && (_list.stale() || _shownIndex != frame.index || _shownRevision != frame.revision);
    }

    /**
     * Keeps the panel's query, so the list shows only the rows it finds, and answers how many rows it finds with every
     * filter at All, which the area list counts; none without a query, and nothing is counted then.
     */
    std::size_t FilteredList::search(const search::SearchQuery& query, const std::function<std::size_t()>& countEverywhere)
    {
        _list.setQuery(query);
        return query.empty() ? 0 : countEverywhere();
    }

    /**
     * The whole page in one scrolling pane, in the width and height given: the lead at the top, scrolling with the
     * rows, then the rows in their sections. Before the index is read it says so. The rows are taken again before they
     * are drawn where something changed, and after, where a press in the frame changed a filter.
     */
    std::optional<PointedRow> FilteredList::draw(const float width, const float height, const FilteredFrame& frame)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        if (!frame.index) {
            drawMutedText(common::text(_keys.notReadYet), width);
            return std::nullopt;
        }
        if (takesRowsAgain(frame)) {
            refresh(frame);
        }

        const auto lead = frame.lead();
        // the filters' rows stand further apart than the list's rows, as the design's, a row and a gap under the heading;
        // the rule is a gap under the last of them, or under the heading while it is folded
        const float rowStep = look().controlHeight + look().space2 * 2.0f;
        const float filtersTop = look().controlHeight + look().space2;
        const std::size_t optionRows = lead.options.empty() ? 0 : 1 + (_optionsFolded ? 0 : lead.options.size());
        const std::size_t rows = lead.choices.size() + lead.ownRows.size() + optionRows;
        const float ruleTop = _filtersFolded ? rowStep : filtersTop + rowStep * static_cast<float>(rows);
        // the pane reaches into the room of the content pane's scroll bar, which does not show, so its own scroll bar is
        // at the pane's edge, as the other pages'
        auto pointed = drawSectionedList(_list,
            { .id = frame.id,
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(look().controlHeight, height)),
                .headingHelp = std::string(_keys.section),
                .empty = _matchesElsewhere > 0 ? common::pluralText(_keys.matchesElsewhere, _matchesElsewhere, _matchesElsewhere)
                                               : common::text(!_list.query().empty()      ? _keys.nothingMatches
                                                              : frame.nothingHere.empty() ? _keys.nothingHere
                                                                                          : frame.nothingHere),
                .leadHeight = ruleTop + look().frameBorderSize + look().space2,
                .lead =
                    [&](float, float) {
                        return drawLead(lead, ruleTop);
                    },
                .pinned = frame.pinned ? frame.pinned() : std::nullopt,
                .drawRow = frame.drawRow });
        if (_list.stale()) {
            refresh(frame);
        }

        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Takes the rows again through the view, and counts what the query finds with every filter at All while the
     * filters chosen leave the list with no section, which the empty list tells.
     */
    void FilteredList::refresh(const FilteredFrame& frame)
    {
        _shownIndex = frame.index;
        _shownRevision = frame.revision;
        frame.refresh();
        _matchesElsewhere = _list.sections().empty() && !_list.query().empty() && frame.countEverywhere ? frame.countEverywhere() : 0;
    }

    /**
     * The lead at the cursor: the rule under it, and while the filters are open the view's own rows, the Options and the
     * choices, a row apart under the heading; then the heading. The last one the ray is on is what the help line tells.
     */
    std::optional<PointedRow> FilteredList::drawLead(const FilterLead& lead, const float ruleTop)
    {
        const auto top = ImGui::GetCursorScreenPos();
        const float rowWidth = controls::rowWidth();
        const float rowStep = look().controlHeight + look().space2 * 2.0f;
        ImGui::GetWindowDrawList()->AddLine(ImVec2(top.x, top.y + ruleTop), ImVec2(top.x + rowWidth, top.y + ruleTop), colors().rule, look().frameBorderSize);
        std::optional<PointedRow> pointed;
        if (!_filtersFolded) {
            const float rowsTop = top.y + look().controlHeight + look().space2;
            auto row = static_cast<float>(lead.choices.size());
            for (const auto& ownRow : lead.ownRows) {
                if (auto own = ownRow(ImVec2(top.x, rowsTop + rowStep * row))) {
                    pointed = std::move(own);
                }
                row += 1.0f;
            }
            if (!lead.options.empty()) {
                if (auto options = drawOptions(lead, ImVec2(top.x, rowsTop + rowStep * row), rowWidth, rowStep)) {
                    pointed = std::move(options);
                }
            }
            for (std::size_t place = 0; place < lead.choices.size(); ++place) {
                if (auto choice = drawChoice(lead.choices[place], ImVec2(top.x, rowsTop + rowStep * static_cast<float>(place)))) {
                    pointed = std::move(choice);
                }
            }
        }
        if (auto heading = drawHeading(lead, top, rowWidth)) {
            pointed = std::move(heading);
        }
        return pointed;
    }

    /**
     * The filters' folding heading, at the top: what they choose, and how many rows the list holds. A press folds the
     * choices, the view's rows and Options away, so more of the list fits, or opens them. Its target is the row of
     * the heading's key.
     */
    std::optional<PointedRow> FilteredList::drawHeading(const FilterLead& lead, const ImVec2& pos, const float width)
    {
        std::optional<PointedRow> pointed;
        ImGui::SetCursorScreenPos(pos);
        const auto row = controls::addFoldingRow("##filters", _filtersFolded);
        if (row.pressed) {
            controls::get().pulse();
        }
        if (row.shown) {
            const std::array counts{ controls::MarkedCount{ .mark = controls::CountMark::None, .text = std::to_string(lead.listed), .color = colors().muted } };
            controls::drawFoldingHeading(lead.heading, pos, width, _filtersFolded, counts);
            controls::targets().add(controls::target::ROW, _keys.filters, ImRect(pos, ImVec2(pos.x + width, pos.y + look().controlHeight)));
        }
        if (row.pointed) {
            pointed = PointedRow{ .text = lead.heading, .help = common::text(std::string(_keys.filters) + (_filtersFolded ? ".helpFolded" : ".help")) };
        }
        return pointed;
    }

    /**
     * A choice's row at a place: the framework's dropdown of its options, each with its count and its lead, a rule
     * after the option given, its slot kept so it lines up with the rows under it. Picking an option gives its place to
     * the view and takes the rows again. The help line tells the option the ray is on in the open list.
     */
    std::optional<PointedRow> FilteredList::drawChoice(const FilterChoice& choice, const ImVec2& pos)
    {
        const auto label = common::text(choice.key);
        auto option = choice.chosen;
        std::optional<std::size_t> pointedOption;
        ImGui::SetCursorScreenPos(pos);
        if (controls::labelledDropdown(label,
                option,
                choice.names,
                { .slot = slotWidth(), .key = choice.key },
                { .details = choice.counts, .leads = choice.leads, .ruleAfter = choice.ruleAfter },
                &pointedOption) &&
            option < choice.names.size()) {
            if (choice.pick) {
                choice.pick(option);
            }
            _list.markStale();
        }
        if (pointedOption && *pointedOption < choice.names.size()) {
            return PointedRow{ .text = label, .help = choice.optionHelp ? choice.optionHelp(*pointedOption) : std::string(choice.names[*pointedOption]) };
        }
        if (ImGui::IsItemHovered()) {
            return PointedRow{ .text = label, .help = choice.help };
        }
        return std::nullopt;
    }

    /**
     * The Options' folding heading, folded at first, and while it is open a switch for each option, a row apart under
     * it. A press gives the switch's new state to the view, and the rows are taken again. Its target is the row of the
     * heading's key.
     */
    std::optional<PointedRow> FilteredList::drawOptions(const FilterLead& lead, const ImVec2& pos, const float width, const float rowStep)
    {
        std::optional<PointedRow> pointed;
        ImGui::SetCursorScreenPos(pos);
        const auto title = common::text(_keys.options);
        const auto row = controls::addFoldingRow("##options", _optionsFolded);
        if (row.pressed) {
            controls::get().pulse();
        }
        if (row.shown) {
            controls::drawFoldingHeading(title, pos, width, _optionsFolded);
            controls::targets().add(controls::target::ROW, _keys.options, ImRect(pos, ImVec2(pos.x + width, pos.y + look().controlHeight)));
        }
        if (row.pointed) {
            pointed = PointedRow{ .text = title, .help = common::text(std::string(_keys.options) + (_optionsFolded ? ".helpFolded" : ".help")) };
        }
        if (_optionsFolded) {
            return pointed;
        }

        const auto offText = common::text("row.off");
        const auto onText = common::text("row.on");
        for (std::size_t place = 0; place < lead.options.size(); ++place) {
            const auto& option = lead.options[place];
            bool on = option.on;
            const auto label = common::text(option.key);
            ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + rowStep * static_cast<float>(place + 1)));
            if (controls::labelledSwitcher(label, on, { .slot = slotWidth(), .key = option.key }, offText.c_str(), onText.c_str()) && option.set) {
                option.set(on);
                _list.markStale();
            }
            if (ImGui::IsItemHovered()) {
                pointed = PointedRow{ .text = label, .help = common::text(std::string(option.key) + ".help") };
            }
        }
        return pointed;
    }
}
