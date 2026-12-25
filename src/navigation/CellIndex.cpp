#include "CellIndex.h"

#include <algorithm>
#include <map>
#include <utility>

namespace cheats_tools::navigation
{
    /**
     * Whether a plugin has a cell at a square of the worldspace.
     */
    bool CellWorld::has(const Square& square) const
    {
        return std::ranges::binary_search(squares, square);
    }

    /**
     * How far a worldspace's squares go each way; the center's square alone for one with none.
     */
    SquareBounds boundsOf(const CellWorld& world)
    {
        if (world.squares.empty()) {
            return {};
        }
        SquareBounds bounds{ .least = world.squares.front(), .most = world.squares.front() };
        for (const auto& square : world.squares) {
            bounds.least = { .x = (std::min)(bounds.least.x, square.x), .y = (std::min)(bounds.least.y, square.y) };
            bounds.most = { .x = (std::max)(bounds.most.x, square.x), .y = (std::max)(bounds.most.y, square.y) };
        }
        return bounds;
    }

    /**
     * The cells by what they are listed by, case ignored as the search folds it, those of one name by editor ID, the nameless last.
     */
    CellIndex::CellIndex(std::vector<std::string> plugins, std::vector<Cell> cells, std::vector<CellWorld> worlds)
        : _plugins(std::move(plugins)),
          _cells(std::move(cells)),
          _worlds(std::move(worlds))
    {
        search::sortByIdentifier(_cells, &Cell::shown, [](const Cell& cell) {
            return std::pair(cell.editorId, cell.formId);
        });
        std::ranges::stable_partition(_cells, [](const Cell& cell) {
            return !cell.nameless;
        });
        std::vector<bool> has(_plugins.size(), false);
        for (const auto& cell : _cells) {
            _names.emplace_back(cell.name);
            _editorIds.push_back(search::foldedIdentifier(cell.editorId));
            if (cell.plugin < has.size()) {
                has[cell.plugin] = true;
            }
        }
        for (std::size_t plugin = 0; plugin < has.size(); ++plugin) {
            if (has[plugin]) {
                _sources.push_back(plugin);
            }
        }
    }

    bool CellIndex::isIn(const Cell& cell, const std::optional<std::size_t> plugin, const std::optional<CellKind> kind) const
    {
        return (!plugin || cell.plugin == *plugin) && (!kind || cell.kind == *kind);
    }

    /**
     * The places of the cells of a plugin and a kind, any with none, that a query finds: every word of it starting a word
     * of the name, or of the editor ID or the editor ID itself, or the whole of it the form ID or the form ID within the
     * plugin.
     */
    std::vector<std::size_t> CellIndex::find(const std::optional<std::size_t> plugin, const std::optional<CellKind> kind, const search::SearchQuery& query) const
    {
        const auto formId = search::formIdQuery(query.text());
        std::vector<std::size_t> found;
        for (std::size_t place = 0; place < _cells.size(); ++place) {
            const auto& cell = _cells[place];
            if (isIn(cell, plugin, kind) && (query.empty() || search::matches(query, _names[place]) || search::matches(query, _editorIds[place]) ||
                                                (formId && (*formId == cell.formId || *formId == cell.localId)))) {
                found.push_back(place);
            }
        }
        return found;
    }

    std::size_t CellIndex::count(const std::optional<std::size_t> plugin, const std::optional<CellKind> kind) const
    {
        return static_cast<std::size_t>(std::ranges::count_if(_cells, [&](const Cell& cell) {
            return isIn(cell, plugin, kind);
        }));
    }

    /**
     * The cell listed of a plugin's form, null for one it does not list.
     */
    const Cell* CellIndex::byForm(const std::string_view plugin, const std::uint32_t localId) const
    {
        const auto found = std::ranges::find_if(_cells, [&](const Cell& cell) {
            return cell.localId == localId && cell.plugin < _plugins.size() && _plugins[cell.plugin] == plugin;
        });
        return found == _cells.end() ? nullptr : &*found;
    }

    /**
     * The exterior cell listed at a square of a worldspace, null where the cell there has no editor ID, or there is none.
     */
    const Cell* CellIndex::at(const std::size_t world, const Square& square) const
    {
        const auto found = std::ranges::find_if(_cells, [&](const Cell& cell) {
            return cell.kind == CellKind::Exterior && cell.world == world && cell.square == square;
        });
        return found == _cells.end() ? nullptr : &*found;
    }

    std::optional<std::size_t> CellIndex::worldByForm(const std::string_view plugin, const std::uint32_t localId) const
    {
        const auto found = std::ranges::find_if(_worlds, [&](const CellWorld& world) {
            return world.localId == localId && world.plugin == plugin;
        });
        return found == _worlds.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - _worlds.begin()));
    }

    /**
     * Puts the files' cells together, the files in load order. A cell several plugins have is named by the last of them
     * that gives it an editor ID; a worldspace, in the order its first cell comes, has the squares of them all. The
     * worldspaces' names are the game's to give.
     */
    Exteriors mergeExteriors(const std::vector<std::vector<FileCell>>& files)
    {
        Exteriors merged;
        std::map<std::pair<std::string, std::uint32_t>, std::size_t> worlds;
        std::map<std::pair<std::string, std::uint32_t>, std::size_t> named;
        for (const auto& file : files) {
            for (const auto& cell : file) {
                const auto [world, isNew] = worlds.try_emplace({ cell.world.plugin, cell.world.localId }, merged.worlds.size());
                if (isNew) {
                    merged.worlds.push_back({ .plugin = cell.world.plugin, .localId = cell.world.localId });
                }
                merged.worlds[world->second].squares.push_back({ .x = cell.x, .y = cell.y });
                if (cell.editorId.empty()) {
                    continue;
                }
                const auto [place, isFirst] = named.try_emplace({ cell.cell.plugin, cell.cell.localId }, merged.named.size());
                if (isFirst) {
                    merged.named.push_back(cell);
                } else {
                    merged.named[place->second] = cell;
                }
            }
        }
        for (auto& world : merged.worlds) {
            std::ranges::sort(world.squares);
            const auto rest = std::ranges::unique(world.squares);
            world.squares.erase(rest.begin(), rest.end());
        }
        return merged;
    }
}
