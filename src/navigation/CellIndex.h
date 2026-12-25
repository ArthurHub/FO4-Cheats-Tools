#pragma once

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "PluginCells.h"
#include "search/Search.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::navigation
{
    enum class CellKind : std::uint8_t
    {
        Interior,
        Exterior
    };

    inline constexpr std::array<std::string_view, 2> CELL_KIND_IDS{ "interiors", "exteriors" };

    /**
     * A grid square of a worldspace, 4096 units a side.
     */
    struct Square
    {
        std::int32_t x = 0;
        std::int32_t y = 0;

        auto operator<=>(const Square&) const = default;
    };

    /**
     * A worldspace of the load order: its plugin and form ID within it, its editor ID and the game's name of it, and the
     * squares the plugins have a cell at, in order.
     */
    struct CellWorld
    {
        std::string plugin;
        std::uint32_t localId = 0;
        std::string editorId;
        std::string name;
        std::vector<Square> squares;

        [[nodiscard]] bool has(const Square& square) const;
    };

    /**
     * The least and the most of a worldspace's squares each way.
     */
    struct SquareBounds
    {
        Square least;
        Square most;
    };

    SquareBounds boundsOf(const CellWorld& world);

    /**
     * A cell the page lists: an interior, or an exterior with an editor ID, its plugin by its place in the index's
     * plugins, its form ID in this game and within its plugin, its name where the game has one, its editor ID, and an
     * exterior's worldspace, by its place in the index's, and square.
     */
    struct Cell
    {
        std::uint32_t formId = 0;
        std::size_t plugin = 0;
        std::uint32_t localId = 0;
        std::string name;
        std::string editorId;
        // neither a name nor an editor ID: `editorId` is its form ID, and it is listed after the others
        bool nameless = false;
        CellKind kind = CellKind::Interior;
        std::size_t world = 0;
        Square square;

        // what the cell is listed by: its name, else its editor ID
        [[nodiscard]] const std::string& shown() const
        {
            return name.empty() ? editorId : name;
        }
    };

    /**
     * Every cell of the load order to go to by name, in name order, the nameless last, and its worldspaces with their squares, in load order.
     * Places in it are stable for its life.
     */
    class CellIndex
    {
    public:
        CellIndex(std::vector<std::string> plugins, std::vector<Cell> cells, std::vector<CellWorld> worlds);

        [[nodiscard]] const std::vector<std::string>& plugins() const
        {
            return _plugins;
        }

        [[nodiscard]] const std::vector<Cell>& cells() const
        {
            return _cells;
        }

        [[nodiscard]] const std::vector<CellWorld>& worlds() const
        {
            return _worlds;
        }

        // the plugins that have cells listed, by place, in load order
        [[nodiscard]] const std::vector<std::size_t>& sources() const
        {
            return _sources;
        }

        [[nodiscard]] std::vector<std::size_t> find(std::optional<std::size_t> plugin, std::optional<CellKind> kind, const search::SearchQuery& query) const;
        [[nodiscard]] std::size_t count(std::optional<std::size_t> plugin, std::optional<CellKind> kind) const;
        [[nodiscard]] const Cell* byForm(std::string_view plugin, std::uint32_t localId) const;
        [[nodiscard]] const Cell* at(std::size_t world, const Square& square) const;
        [[nodiscard]] std::optional<std::size_t> worldByForm(std::string_view plugin, std::uint32_t localId) const;

    private:
        [[nodiscard]] bool isIn(const Cell& cell, std::optional<std::size_t> plugin, std::optional<CellKind> kind) const;

        std::vector<std::string> _plugins;
        std::vector<Cell> _cells;
        std::vector<CellWorld> _worlds;
        // each cell's name and editor ID, folded once
        std::vector<search::FoldedName> _names;
        std::vector<search::FoldedName> _editorIds;
        std::vector<std::size_t> _sources;
    };

    /**
     * What the plugins' files have of the exterior cells, put together: the named cells, each as the last plugin that has
     * it names it, and each worldspace's squares.
     */
    struct Exteriors
    {
        std::vector<FileCell> named;
        std::vector<CellWorld> worlds;
    };

    Exteriors mergeExteriors(const std::vector<std::vector<FileCell>>& files);
}
