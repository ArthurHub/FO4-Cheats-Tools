#include "MapMarkersView.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <utility>

#include <imgui_internal.h>

#include "NavigationActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Choices.h"
#include "core/imgui/controls/Frames.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"
#include "core/imgui/controls/Text.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"
#include "ui/SectionedListPane.h"

using cheats_tools::navigation::ALL_WORLDSPACES;
using cheats_tools::navigation::MARKER_FILTER_IDS;
using cheats_tools::navigation::MarkerFilter;
using cheats_tools::navigation::MarkerList;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::colors;
    using cheats_tools::ui::look;

    // the keys of the filters' rows: their texts, and their targets
    constexpr auto FROM_KEY = "markers.from";
    constexpr auto FILTER_KEY = "markers.filter";
    constexpr auto FILTERS_KEY = "markers.filters";

    /**
     * A marker's target key: its reference's plugin and local form ID, as Go takes it.
     */
    std::string markerKey(const cheats_tools::navigation::MarkerRecord& record)
    {
        return std::format("{}:0x{:X}", record.plugin, record.localId);
    }

}

namespace cheats_tools::areas::navigation
{
    /**
     * The whole page in one scrolling pane, as World » Weather's: the filters' folding heading and, while it is open,
     * From and Filter, at the top as the list's lead, a rule under them; then the markers in their sections. Before the
     * game's data is loaded it says the markers are read then.
     */
    std::optional<ui::PointedRow> MapMarkersView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const auto list = _host.markers();
        if (!list) {
            ui::drawMutedText(common::text("markers.notReadYet"), width);
            return std::nullopt;
        }
        if (_list.stale() || _shownList != list) {
            refresh(*list);
        }

        // the filters' rows stand further apart than the list's rows, as the item browser's, a row and a gap under the
        // heading; the rule is a gap under the last of them, or under the heading while it is folded
        const float rowStep = look().controlHeight + look().space2 * 2.0f;
        const float filtersTop = look().controlHeight + look().space2;
        const float ruleTop = _filtersFolded ? rowStep : filtersTop + rowStep * 2.0f;
        // the pane reaches into the room of the content pane's scroll bar, which does not show, so its own scroll bar is
        // at the pane's edge, as the other pages'
        auto pointed = ui::drawSectionedList(_list,
            { .id = "MarkerRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(look().controlHeight, height)),
                .headingHelp = "markers.section",
                .empty = _matchesElsewhere > 0 ? common::pluralText("markers.matchesElsewhere", _matchesElsewhere, _matchesElsewhere)
                                               : common::text(_list.query().empty() ? "markers.none" : "markers.nothingMatches"),
                .leadHeight = ruleTop + look().frameBorderSize + look().space2,
                .lead =
                    [&](float, float) {
                        const auto top = ImGui::GetCursorScreenPos();
                        const float rowWidth = controls::rowWidth();
                        ImGui::GetWindowDrawList()->AddLine(ImVec2(top.x, top.y + ruleTop), ImVec2(top.x + rowWidth, top.y + ruleTop), colors().rule, look().frameBorderSize);
                        std::optional<ui::PointedRow> leadPointed;
                        if (!_filtersFolded) {
                            if (auto filter = drawFilter(ImVec2(top.x, top.y + filtersTop + rowStep))) {
                                leadPointed = std::move(filter);
                            }
                            if (auto from = drawFrom(*list, ImVec2(top.x, top.y + filtersTop))) {
                                leadPointed = std::move(from);
                            }
                        }
                        if (auto heading = drawFiltersHeading(top, rowWidth)) {
                            leadPointed = std::move(heading);
                        }
                        return leadPointed;
                    },
                .drawRow =
                    [&](const std::size_t section, const std::size_t row, float) {
                        return drawMarker(*list, _sections[section].markers[row]);
                    } });
        if (_list.stale()) {
            refresh(*list);
        }

        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the markers it finds, and answers how many markers of every
     * worldspace match it, which the area list counts. Asking reads the markers the first time.
     */
    std::size_t MapMarkersView::search(const search::SearchQuery& query)
    {
        _list.setQuery(query);
        if (query.empty()) {
            return 0;
        }
        const auto list = _host.markers();
        return list ? list->find(std::nullopt, query).size() : 0;
    }

    /**
     * Opened by a search, the page shows what it found in every worldspace, with no filter, as the area list counted it.
     */
    void MapMarkersView::shown(const bool searching)
    {
        if (searching) {
            _from = 0;
            _filter = 0;
        }
        _list.markStale();
    }

    void MapMarkersView::setFrom(const std::size_t from)
    {
        _from = from;
        _list.markStale();
    }

    void MapMarkersView::setFilter(const std::size_t filter)
    {
        _filter = filter;
        _list.markStale();
    }

    /**
     * Takes the list's markers again, by worldspace, and the texts of From and Filter: All worldspaces, then each
     * worldspace, each with how many markers it has; each filter with how many of From's markers it keeps. A choice the
     * list does not have is the first. A change of what it lists starts it at its top.
     */
    void MapMarkersView::refresh(const MarkerList& list)
    {
        _shownList = &list;
        if (_from > list.worldspaces().size()) {
            _from = 0;
        }
        if (_filter >= MARKER_FILTER_IDS.size()) {
            _filter = 0;
        }
        const auto chosen = _from == 0 ? std::nullopt : std::optional(_from - 1);
        _shown = list.find(chosen, _list.query(), static_cast<MarkerFilter>(_filter));
        _sections.clear();
        for (const auto place : _shown) {
            const auto worldspace = list.markers()[place].worldspace;
            if (_sections.empty() || _sections.back().worldspace != worldspace) {
                _sections.push_back({ .worldspace = worldspace });
            }
            _sections.back().markers.push_back(place);
        }
        // with All worldspaces each has a folding heading; one worldspace's markers stand alone, as From names it
        std::vector<ui::ListSection> sections;
        for (const auto& section : _sections) {
            const auto& worldspace = list.worldspaces()[section.worldspace];
            sections.push_back({ .id = worldspace.id, .name = worldspace.name, .count = section.markers.size(), .rows = section.markers.size() });
        }
        _list.setSections(std::move(sections), _from == 0 ? ui::Headings::Folding : ui::Headings::None);
        _matchesElsewhere = _shown.empty() && !_list.query().empty() ? list.find(std::nullopt, _list.query()).size() : 0;

        _fromNames = { common::text("markers.source.all") };
        _fromCounts = { std::to_string(list.markers().size()) };
        for (const auto& worldspace : list.worldspaces()) {
            _fromNames.push_back(worldspace.name);
            _fromCounts.push_back(std::to_string(worldspace.count));
        }
        _filterNames.clear();
        _filterCounts.clear();
        for (std::size_t filter = 0; filter < MARKER_FILTER_IDS.size(); ++filter) {
            _filterNames.push_back(common::text(std::string(FILTER_KEY) + "." + std::string(MARKER_FILTER_IDS[filter])));
            _filterCounts.push_back(std::to_string(list.find(chosen, {}, static_cast<MarkerFilter>(filter)).size()));
        }
    }

    /**
     * What the filters choose, as their heading says it: From's choice, and the filter's after it where it is not All,
     * "Commonwealth · Discovered".
     */
    std::string MapMarkersView::choiceName() const
    {
        auto text = _from < _fromNames.size() ? _fromNames[_from] : std::string();
        if (_filter > 0 && _filter < _filterNames.size()) {
            text += " \xC2\xB7 " + _filterNames[_filter];
        }
        return text;
    }

    /**
     * From's choice as Show and Enable take it: `all`, or the worldspace's id.
     */
    std::string MapMarkersView::worldspaceId(const MarkerList& list) const
    {
        return _from == 0 || _from > list.worldspaces().size() ? std::string(ALL_WORLDSPACES) : list.worldspaces()[_from - 1].id;
    }

    /**
     * The filters' folding heading, at the top: what they choose, "Commonwealth · Discovered", and how many markers the
     * list holds. A press folds From and Filter away, so more of the list fits, or opens them.
     */
    std::optional<ui::PointedRow> MapMarkersView::drawFiltersHeading(const ImVec2& pos, const float width)
    {
        std::optional<ui::PointedRow> pointed;
        ImGui::SetCursorScreenPos(pos);
        const auto text = choiceName();
        const auto row = controls::addFoldingRow("##filters", _filtersFolded);
        if (row.pressed) {
            controls::get().pulse();
        }
        if (row.shown) {
            const std::array counts{ controls::MarkedCount{ .mark = controls::CountMark::None, .text = std::to_string(_shown.size()), .color = colors().muted } };
            controls::drawFoldingHeading(text, pos, width, _filtersFolded, counts);
            controls::targets().add(controls::target::ROW, FILTERS_KEY, ImRect(pos, ImVec2(pos.x + width, pos.y + look().controlHeight)));
        }
        if (row.pointed) {
            pointed = ui::PointedRow{ .text = text, .help = common::text(_filtersFolded ? "markers.filters.helpFolded" : "markers.filters.help") };
        }
        return pointed;
    }

    /**
     * From: the framework's dropdown of All worldspaces, a rule, then each worldspace, each with how many markers it has,
     * its slot kept so it lines up with the rows under it. Picking one takes the list's markers again. The help line
     * tells the worldspace the ray is on in the open list.
     */
    std::optional<ui::PointedRow> MapMarkersView::drawFrom(const MarkerList& list, const ImVec2& pos)
    {
        std::vector<std::string_view> texts(_fromNames.begin(), _fromNames.end());
        std::vector<std::string_view> details(_fromCounts.begin(), _fromCounts.end());
        const auto label = common::text(FROM_KEY);
        std::size_t option = _from;
        std::optional<std::size_t> pointedOption;
        ImGui::SetCursorScreenPos(pos);
        if (controls::labelledDropdown(label, option, texts, { .slot = ui::slotWidth(), .key = FROM_KEY }, { .details = details, .ruleAfter = 0 }, &pointedOption) &&
            option < texts.size()) {
            _from = option;
            _list.markStale();
        }
        if (pointedOption && *pointedOption < texts.size()) {
            return ui::PointedRow{ .text = label, .help = std::string(texts[*pointedOption]) };
        }
        if (ImGui::IsItemHovered()) {
            const auto count = _from == 0 ? list.markers().size() : list.worldspaces()[_from - 1].count;
            return ui::PointedRow{ .text = label, .help = common::pluralText("markers.from.help", count, count) };
        }
        return std::nullopt;
    }

    /**
     * Filter: the framework's dropdown of All, Enabled (in the world), Discovered (on the map) and Visited (with fast
     * travel), each with how many of From's markers it keeps, its slot kept so it lines up with the rows under it.
     * Picking one takes the list's markers again. The help line tells what the option the ray is on in the open list
     * keeps.
     */
    std::optional<ui::PointedRow> MapMarkersView::drawFilter(const ImVec2& pos)
    {
        std::vector<std::string_view> texts(_filterNames.begin(), _filterNames.end());
        std::vector<std::string_view> details(_filterCounts.begin(), _filterCounts.end());
        const auto label = common::text(FILTER_KEY);
        std::size_t option = _filter;
        std::optional<std::size_t> pointedOption;
        ImGui::SetCursorScreenPos(pos);
        if (controls::labelledDropdown(label, option, texts, { .slot = ui::slotWidth(), .key = FILTER_KEY }, { .details = details, .ruleAfter = 0 }, &pointedOption) &&
            option < texts.size()) {
            _filter = option;
            _list.markStale();
        }
        if (pointedOption && *pointedOption < MARKER_FILTER_IDS.size()) {
            return ui::PointedRow{ .text = label, .help = common::text(std::string(FILTER_KEY) + "." + std::string(MARKER_FILTER_IDS[*pointedOption]) + ".help") };
        }
        if (ImGui::IsItemHovered()) {
            return ui::PointedRow{ .text = label, .help = common::formatText("markers.filter.help", _filter < _filterCounts.size() ? _filterCounts[_filter] : std::string()) };
        }
        return std::nullopt;
    }

    /**
     * A marker's row at the cursor, an action row (ui::drawActionRow): its name, a tag (Not discovered while the map does
     * not show it, else Not visited while it has no fast travel), the tag's button (Discover, Visit) before Go, and the
     * favorite star in the slot. Only a press on a button runs it, as Go goes through a loading screen. The help line
     * says what the tag means, what Go or the button the ray is on does, the worldspace, and whether the reference is
     * disabled in the game.
     */
    std::optional<ui::PointedRow> MapMarkersView::drawMarker(const MarkerList& list, const std::size_t place)
    {
        std::optional<ui::PointedRow> pointed;
        const auto& marker = list.markers()[place];
        const auto& record = marker.record;
        const auto key = markerKey(record);
        const auto found = ui::foundIn(_list.query(), record.name);
        const auto tag = !record.shown ? common::text("markers.row.notDiscovered") : !record.fastTravel ? common::text("markers.row.notVisited") : std::string();
        // the tag's button: Discover for a marker not on the map, Visit for one with no fast travel, none for one visited
        const char* button = !record.shown ? DISCOVER_MARKER : !record.fastTravel ? VISIT_MARKER : nullptr;
        const auto buttonText = button ? common::text(std::string("action.") + button) : std::string();
        std::size_t stop = 0;
        const ui::RowFavorite favorite{ .action = GO_MARKER, .params = { { "marker", actions::FormRef{ .plugin = record.plugin, .localId = record.localId } } } };
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = record.name,
                .buttonText =
                    [](int) {
                        return common::text(std::string("action.") + GO_MARKER);
                    },
                .mark = _resultMarker == place ? _result.mark() : controls::Mark::None,
                .found = found,
                .tag = tag,
                .secondText = buttonText,
                .wholeRow = false,
                .favorite = &favorite },
            stop);
        const auto keep = [this, place](const actions::ActionResult& result) {
            _result.set(result);
            _resultMarker = place;
        };
        if (drawn.pressed) {
            _host.run(GO_MARKER, favorite.params, keep);
        } else if (drawn.second && button) {
            _host.run(button, favorite.params, keep);
            // a flag set can take the marker out of the filter
            _list.markStale();
        }
        if (_resultMarker == place) {
            _result.follow(drawn.hovered);
        }
        if (drawn.onStar) {
            pointed = ui::favoritePointed();
        } else if (drawn.hovered) {
            std::string help;
            if (drawn.onSecond && button) {
                help = common::text(std::string("action.") + button + ".help");
            } else {
                help = common::formatText("markers.row.help", list.worldspaces()[marker.worldspace].name);
                if (!record.shown || !record.fastTravel) {
                    help = common::text(!record.shown ? "markers.row.helpNotDiscovered" : "markers.row.helpNotVisited") + " " + help;
                }
            }
            if (record.disabled) {
                help += " " + common::text("markers.row.helpDisabled");
            }
            ui::PointedRow pointedRow{ .text = record.name, .help = std::move(help) };
            if (_resultMarker == place) {
                _result.tell(pointedRow);
            }
            pointed = std::move(pointedRow);
        }
        return pointed;
    }
}
