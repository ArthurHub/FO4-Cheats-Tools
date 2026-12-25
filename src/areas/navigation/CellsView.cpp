#include "CellsView.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

#include <imgui.h>

#include "Cells.h"
#include "NavigationActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "core/perf/Perf.h"
#include "ui/Rows.h"

using cheats_tools::navigation::boundsOf;
using cheats_tools::navigation::CELL_KIND_IDS;
using cheats_tools::navigation::CellIndex;
using cheats_tools::navigation::CellKind;

namespace
{
    namespace controls = f4cf::imgui::controls;

    constexpr auto FROM_KEY = "cells.from";
    constexpr auto TYPE_KEY = "cells.type";

    // the section of a worldspace's square, and its rows' keys in their order: their texts, and their targets
    constexpr auto SQUARE_SECTION = "square";
    constexpr auto WORLD_KEY = "cells.worldspace";
    constexpr auto X_KEY = "cells.x";
    constexpr auto Y_KEY = "cells.y";
    constexpr auto GO_KEY = "cells.go";
    constexpr std::size_t SQUARE_ROWS = 4;

    /**
     * A kind's name in the Type list and as its section's heading, every kind's for none.
     */
    std::string kindName(const std::optional<CellKind> kind)
    {
        return common::text(kind ? "cells.kind." + std::string(CELL_KIND_IDS[static_cast<std::size_t>(*kind)]) : "cells.kind.all");
    }

    /**
     * An option's place in a choice, the first where it is not listed.
     */
    template <typename T>
    std::size_t placeOf(const std::vector<T>& options, const T& option)
    {
        const auto found = std::ranges::find(options, option);
        return found == options.end() ? 0 : static_cast<std::size_t>(found - options.begin());
    }
}

namespace cheats_tools::areas::navigation
{
    /**
     * By square starts folded: it stands above the cells, which are asked for far more.
     */
    CellsView::CellsView(CellsHost host)
        : _host(std::move(host))
    {
        _browser.list().toggle(SQUARE_SECTION);
    }

    /**
     * The whole page in one scrolling pane (ui::FilteredList): the filters at the top as the list's lead, then the
     * sections.
     */
    std::optional<ui::PointedRow> CellsView::draw(const float width, const float height)
    {
        const auto index = _host.index();
        return _browser.draw(width,
            height,
            { .id = "CellRows",
                .index = index,
                .refresh =
                    [&] {
                        refresh(*index);
                    },
                .countEverywhere =
                    [&] {
                        return index->find(std::nullopt, std::nullopt, _browser.query()).size();
                    },
                .lead =
                    [&] {
                        return lead();
                    },
                .pinned =
                    [&] {
                        return _typed.pinned();
                    },
                .drawRow =
                    [&](const std::size_t section, const std::size_t row, float) {
                        const auto& shown = _sections[section];
                        return shown.id == SQUARE_SECTION ? drawSquareRow(*index, section, row) : drawCell(*index, shown.cells[row]);
                    } });
    }

    /**
     * Keeps the panel's query, so the page shows only the cells it finds, and answers how many of every plugin and type
     * match it, which the area list counts.
     */
    std::size_t CellsView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("CellsView::search");
        return _browser.search(query, [&] {
            const auto index = _host.index();
            return index ? index->find(std::nullopt, std::nullopt, query).size() : 0;
        });
    }

    /**
     * The page is shown: opened by a search, it shows what the search found in every plugin and type, as the area list
     * counted it.
     */
    void CellsView::shown(const bool searching)
    {
        if (searching) {
            _plugin.reset();
            _kind.reset();
        }
        _browser.markStale();
    }

    void CellsView::setSource(const std::optional<std::size_t> plugin)
    {
        _plugin = plugin;
        _browser.markStale();
    }

    void CellsView::setKind(const std::optional<CellKind> kind)
    {
        _kind = kind;
        _browser.markStale();
    }

    /**
     * Takes the page's cells again, in a section for each kind that has any, By square above them where every plugin's
     * exteriors are listed and nothing is searched; and the options of From and Type with their counts: each plugin with
     * cells of the type, the one chosen always, and every type.
     */
    void CellsView::refresh(const CellIndex& index)
    {
        _sourceOptions.assign(1, std::nullopt);
        _sourceNames.assign(1, common::text("cells.source.all"));
        _sourceCounts.assign(1, std::to_string(index.count(std::nullopt, _kind)));
        for (const auto plugin : index.sources()) {
            const auto count = index.count(plugin, _kind);
            if (count > 0 || plugin == _plugin) {
                _sourceOptions.emplace_back(plugin);
                _sourceNames.push_back(index.plugins()[plugin]);
                _sourceCounts.push_back(std::to_string(count));
            }
        }
        _kindOptions.clear();
        _kindNames.clear();
        _kindCounts.clear();
        for (const auto kind : { std::optional<CellKind>(), std::optional(CellKind::Interior), std::optional(CellKind::Exterior) }) {
            _kindOptions.push_back(kind);
            _kindNames.push_back(kindName(kind));
            _kindCounts.push_back(std::to_string(index.count(_plugin, kind)));
        }

        _sections.clear();
        _listed = 0;
        std::vector<ui::ListSection> sections;
        if (_browser.query().empty() && !_plugin && _kind != CellKind::Interior && !index.worlds().empty()) {
            _world = (std::min)(_world, index.worlds().size() - 1);
            sections.push_back({ .id = SQUARE_SECTION, .name = common::text("cells.square.section"), .rows = SQUARE_ROWS, .help = "cells.square.section" });
            _sections.push_back({ .id = SQUARE_SECTION });
        }
        for (const auto kind : { CellKind::Interior, CellKind::Exterior }) {
            auto places = _kind && *_kind != kind ? std::vector<std::size_t>() : index.find(_plugin, kind, _browser.query());
            if (places.empty()) {
                continue;
            }
            const auto id = std::string(CELL_KIND_IDS[static_cast<std::size_t>(kind)]);
            _listed += places.size();
            sections.push_back({ .id = id, .name = kindName(kind), .count = places.size(), .rows = places.size() });
            _sections.push_back({ .id = id, .cells = std::move(places) });
        }
        const auto headings = _sections.size() > 1 ? ui::Headings::Folding : ui::Headings::Plain;
        _browser.list().setSections(std::move(sections), headings);
    }

    /**
     * What stands above the cells: the heading, what the filters choose ("Fallout4.esm · Interiors"), then From and Type,
     * each its options with their counts, a rule after the first, which is all of them.
     */
    ui::FilterLead CellsView::lead()
    {
        const auto source = placeOf(_sourceOptions, _plugin);
        const auto kind = placeOf(_kindOptions, _kind);
        ui::FilterLead lead{ .heading = std::format("{} \xC2\xB7 {}", _sourceNames[source], _kind ? _kindNames[kind] : common::text("cells.heading.allKinds")), .listed = _listed };
        lead.choices.push_back({ .key = FROM_KEY,
            .names = { _sourceNames.begin(), _sourceNames.end() },
            .chosen = source,
            .counts = { _sourceCounts.begin(), _sourceCounts.end() },
            .ruleAfter = 0,
            .help = common::text("cells.from.help"),
            .pick = [this](const std::size_t option) {
                setSource(_sourceOptions[option]);
            } });
        lead.choices.push_back({ .key = TYPE_KEY,
            .names = { _kindNames.begin(), _kindNames.end() },
            .chosen = kind,
            .counts = { _kindCounts.begin(), _kindCounts.end() },
            .ruleAfter = 0,
            .help = common::text("cells.type.help"),
            .pick = [this](const std::size_t option) {
                setKind(_kindOptions[option]);
            } });
        return lead;
    }

    /**
     * A cell's row: its name, else its editor ID, with what of it the search found; before Go in the muted color a named
     * one's editor ID, and an exterior's worldspace and square; the star. Only a press on the button goes there, as Go goes
     * through a loading screen. The help line has its form ID and plugin.
     */
    std::optional<ui::PointedRow> CellsView::drawCell(const CellIndex& index, const std::size_t place)
    {
        const auto& cell = index.cells()[place];
        const auto& plugin = index.plugins()[cell.plugin];
        const bool exterior = cell.kind == CellKind::Exterior;
        const auto key = std::format("{}:0x{:X}", plugin, cell.localId);
        const auto found = cell.name.empty() ? ui::foundInIdentifier(_browser.query(), cell.editorId) : ui::foundIn(_browser.query(), cell.name);
        auto detail = cell.name.empty() ? std::string() : cell.editorId;
        ui::RowFavorite favorite{ .action = GO_CELL, .params = { { "cell", actions::FormRef{ .plugin = plugin, .localId = cell.localId } } } };
        if (exterior) {
            const auto& world = index.worlds()[cell.world];
            detail = common::formatText("cells.square", world.editorId, cell.square.x, cell.square.y);
            favorite = { .action = GO_SQUARE,
                .params = { { "worldspace", actions::FormRef{ .plugin = world.plugin, .localId = world.localId } }, { "x", cell.square.x }, { "y", cell.square.y } } };
        }
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = cell.shown(),
                .buttonText =
                    [](int) {
                        return common::text(std::string("action.") + GO_CELL);
                    },
                .found = found,
                .wholeRow = false,
                .detail = detail,
                .favorite = &favorite },
            stop,
            _results,
            [&](const ui::ActionRowDrawn&) {
                return common::formatText(exterior ? "cells.row.exterior.help" : "cells.row.interior.help", std::format("{:08X}", cell.formId), plugin);
            });
        if (drawn.pressed) {
            _host.run(favorite.action, favorite.params, _results.keeper(key));
        }
        return drawn.pointed;
    }

    /**
     * A row of By square at the cursor: Worldspace, X, Y, then the square with Go.
     */
    std::optional<ui::PointedRow> CellsView::drawSquareRow(const CellIndex& index, const std::size_t section, const std::size_t row)
    {
        switch (row) {
        case 0:
            return drawWorldspace(index);
        case 1:
        case 2:
            return drawCoordinate(index, { section, row }, row == 1);
        default:
            return drawGoSquare(index);
        }
    }

    /**
     * Chooses a worldspace, at its center: the square 0, 0, else the middle of those it has.
     */
    void CellsView::setWorldspace(const CellIndex& index, const std::size_t world)
    {
        _world = world;
        const auto& chosen = index.worlds()[world];
        _square = {};
        if (!chosen.has(_square)) {
            const auto bounds = boundsOf(chosen);
            _square = { .x = (bounds.least.x + bounds.most.x) / 2, .y = (bounds.least.y + bounds.most.y) / 2 };
        }
    }

    /**
     * The worldspace, by its editor ID, as the console's cow takes it; the help line has the game's name of the one
     * chosen or pointed at.
     */
    std::optional<ui::PointedRow> CellsView::drawWorldspace(const CellIndex& index)
    {
        std::vector<std::string_view> names;
        for (const auto& world : index.worlds()) {
            names.push_back(world.editorId);
        }
        const auto label = common::text(WORLD_KEY);
        auto chosen = _world;
        std::optional<std::size_t> pointed;
        if (controls::labelledDropdown(label, chosen, names, { .slot = ui::slotWidth(), .key = WORLD_KEY }, {}, &pointed) && chosen < names.size()) {
            setWorldspace(index, chosen);
        }
        if (!pointed && !ImGui::IsItemHovered()) {
            return std::nullopt;
        }
        const auto& world = index.worlds()[pointed.value_or(_world)];
        const auto [least, most] = boundsOf(world);
        return ui::PointedRow{ .text = label,
            .help = common::formatText("cells.worldspace.help", world.name.empty() ? world.editorId : world.name, world.plugin, least.x, most.x, least.y, most.y) };
    }

    /**
     * The square's X or Y, in cells, over the range the worldspace has; a typed one is put in it.
     */
    std::optional<ui::PointedRow> CellsView::drawCoordinate(const CellIndex& index, const ui::ListRow place, const bool isX)
    {
        const auto bounds = boundsOf(index.worlds()[_world]);
        const auto key = isX ? X_KEY : Y_KEY;
        const auto label = common::text(key);
        auto& coordinate = isX ? _square.x : _square.y;
        const auto least = static_cast<float>(isX ? bounds.least.x : bounds.least.y);
        // a slider over one value has no way to go
        const auto most = (std::max)(static_cast<float>(isX ? bounds.most.x : bounds.most.y), least + 1.0f);
        auto value = static_cast<float>(coordinate);
        const auto edited = controls::get().text().edited;
        if (controls::labelledSlider(label, value, { .min = least, .max = most, .step = 1.0f }, {}, { .slot = ui::slotWidth(), .key = key })) {
            coordinate = static_cast<std::int32_t>(std::lround(value));
        }
        const bool hovered = ImGui::IsItemHovered();
        _typed.keep(edited, place);
        return hovered ? std::optional(ui::PointedRow{ .text = label, .help = common::text(std::string(key) + ".help") }) : std::nullopt;
    }

    /**
     * The square chosen, by its cell's editor ID, else its worldspace's and the square, with Go and the star; disabled,
     * saying so, where no plugin has a cell there.
     */
    std::optional<ui::PointedRow> CellsView::drawGoSquare(const CellIndex& index)
    {
        const auto& world = index.worlds()[_world];
        const auto name = squareName(index, _world, _square);
        const bool isCell = world.has(_square);
        const ui::RowFavorite favorite{ .action = GO_SQUARE,
            .params = { { "worldspace", actions::FormRef{ .plugin = world.plugin, .localId = world.localId } }, { "x", _square.x }, { "y", _square.y } } };
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = GO_KEY,
                .label = name,
                .buttonText =
                    [](int) {
                        return common::text(std::string("action.") + GO_SQUARE);
                    },
                .enabled = isCell,
                .wholeRow = false,
                .favorite = isCell ? &favorite : nullptr },
            stop,
            _results,
            [&](const ui::ActionRowDrawn&) {
                return isCell ? common::text("cells.go.help") : common::formatText("cells.go.noCell", world.editorId, _square.x, _square.y);
            });
        if (drawn.pressed) {
            _host.run(GO_SQUARE, favorite.params, _results.keeper(GO_KEY));
        }
        return drawn.pointed;
    }
}
