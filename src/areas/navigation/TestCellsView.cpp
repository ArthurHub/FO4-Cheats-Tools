#include "TestCellsView.h"

#include <algorithm>
#include <format>
#include <utility>

#include "NavigationActions.h"
#include "core/common/Texts.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"
#include "ui/SectionedListPane.h"

using cheats_tools::navigation::TEST_CELLS;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::look;
}

namespace cheats_tools::areas::navigation
{
    /**
     * The view of the table, each cell's editor ID folded once as words for the search.
     */
    TestCellsView::TestCellsView(TestCellsHost host)
        : _host(std::move(host))
    {
        for (const auto& cell : TEST_CELLS) {
            _folded.emplace_back(search::identifierWords(cell.editorId));
        }
    }

    /**
     * The list in the height given, in a scrolling pane of its own: under a folding heading per plugin where more than
     * one plugin's cells are listed, each cell a row a gap apart. With no cell it says the search found none, or that
     * the load order has none.
     */
    std::optional<ui::PointedRow> TestCellsView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        if (_list.stale()) {
            refresh();
        }
        // the list reaches into the room of the content pane's scroll bar, which does not show, so its own scroll bar is
        // at the pane's edge, as the other lists'
        auto pointed = ui::drawSectionedList(_list,
            { .id = "TestCellRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(look().controlHeight, height)),
                .headingHelp = "testCells.section",
                .empty = common::text(_list.query().empty() ? "testCells.none" : "testCells.nothingMatches"),
                .drawRow = [&](const std::size_t section, const std::size_t row, float) {
                    return drawCell(_sections[section].cells[row]);
                } });
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the cells it finds, and answers how many of the cells the load
     * order has match it, which the area list counts.
     */
    std::size_t TestCellsView::search(const search::SearchQuery& query)
    {
        _list.setQuery(query);
        return query.empty() ? 0 : find(query).size();
    }

    void TestCellsView::shown([[maybe_unused]] const bool searching)
    {
        _list.markStale();
    }

    /**
     * The places of the table's cells whose plugin the load order has and whose editor ID's words the query finds; every
     * one of them for an empty query. In the table's order.
     */
    std::vector<std::size_t> TestCellsView::find(const search::SearchQuery& query) const
    {
        std::vector<std::size_t> places;
        for (std::size_t place = 0; place < TEST_CELLS.size(); ++place) {
            if (_host.loaded(TEST_CELLS[place]) && (query.empty() || search::matches(query, _folded[place]))) {
                places.push_back(place);
            }
        }
        return places;
    }

    /**
     * Takes the list's cells again, by plugin in the table's order.
     */
    void TestCellsView::refresh()
    {
        _shown = find(_list.query());
        _sections.clear();
        for (const auto place : _shown) {
            const std::string plugin(TEST_CELLS[place].plugin);
            if (_sections.empty() || _sections.back().plugin != plugin) {
                _sections.push_back({ .plugin = plugin });
            }
            _sections.back().cells.push_back(place);
        }
        std::vector<ui::ListSection> sections;
        for (const auto& section : _sections) {
            sections.push_back({ .id = section.plugin, .name = section.plugin, .count = section.cells.size(), .rows = section.cells.size() });
        }
        _list.setSections(std::move(sections), _sections.size() > 1 ? ui::Headings::Folding : ui::Headings::None);
    }

    /**
     * A cell's row at the cursor: its editor ID, Go pressed on its button only, as it goes through a loading screen, and
     * the favorite star in the slot. The help line says what the cell is for (`testCell.<editorID>.help`), and what Go
     * does.
     */
    std::optional<ui::PointedRow> TestCellsView::drawCell(const std::size_t place)
    {
        std::optional<ui::PointedRow> pointed;
        const auto& cell = TEST_CELLS[place];
        const std::string editorId(cell.editorId);
        const auto found = search::matchIdentifierRanges(_list.query(), editorId);
        std::vector<controls::TextRange> ranges;
        for (const auto& range : found) {
            ranges.push_back({ .begin = range.begin, .end = range.end });
        }
        std::size_t stop = 0;
        const ui::RowFavorite favorite{ .action = GO_TEST_CELL, .params = { { "cell", std::string(editorId) } } };
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = editorId,
                .label = editorId,
                .buttonText =
                    [](int) {
                        return common::text(std::string("action.") + GO_TEST_CELL);
                    },
                .mark = _resultCell == place ? _result.mark() : controls::Mark::None,
                .found = ranges,
                .wholeRow = false,
                .favorite = &favorite },
            stop);
        if (drawn.pressed) {
            _host.run(GO_TEST_CELL, favorite.params, [this, place](const actions::ActionResult& result) {
                _result.set(result);
                _resultCell = place;
            });
        }
        if (_resultCell == place) {
            _result.follow(drawn.hovered);
        }
        if (drawn.onStar) {
            pointed = ui::favoritePointed();
        } else if (drawn.hovered) {
            ui::PointedRow pointedRow{ .text = editorId, .help = common::text(std::format("testCell.{}.help", editorId)) + " " + common::text("testCells.row.help") };
            if (_resultCell == place) {
                _result.tell(pointedRow);
            }
            pointed = std::move(pointedRow);
        }
        return pointed;
    }
}
