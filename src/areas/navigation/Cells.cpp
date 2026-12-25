#include "Cells.h"

#include <algorithm>
#include <filesystem>
#include <format>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

#include "NavigationActions.h"
#include "areas/GameForms.h"
#include "core/common/Texts.h"
#include "core/game/Forms.h"
#include "core/game/GameText.h"
#include "core/game/LoadOrder.h"
#include "core/game/PlayerTravel.h"
#include "core/perf/Perf.h"
#include "tool/QueryArgs.h"

using cheats_tools::navigation::Cell;
using cheats_tools::navigation::CELL_KIND_IDS;
using cheats_tools::navigation::CellIndex;
using cheats_tools::navigation::CellKind;
using cheats_tools::navigation::CellWorld;
using cheats_tools::navigation::FileCell;
using cheats_tools::navigation::Square;
using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;

    /**
     * The game's pointers a read of the cells on a worker needs, copied on the game thread: the interiors, of which the
     * game keeps every one, and the worldspaces.
     */
    struct GameCells
    {
        std::vector<RE::TESObjectCELL*> interiors;
        f4cf::game::FormArrays worlds;
    };

    GameCells copyCells()
    {
        GameCells cells{ .worlds = f4cf::game::FormArrays::copy({ RE::ENUM_FORM_ID::kWRLD }) };
        if (const auto data = RE::TESDataHandler::GetSingleton()) {
            for (const auto cell : data->interiorCells) {
                if (cell) {
                    cells.interiors.push_back(cell);
                }
            }
        }
        return cells;
    }

    std::string lowered(std::string text)
    {
        std::ranges::transform(text, text.begin(), [](const unsigned char c) {
            return static_cast<char>(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c);
        });
        return text;
    }

    /**
     * The exterior cells each loaded plugin's file has, in load order, a master named as the game names it, as a plugin
     * can write its name in another case.
     */
    std::vector<std::vector<FileCell>> readFiles(const std::vector<f4cf::game::Plugin>& plugins)
    {
        std::unordered_map<std::string, std::string> spelled;
        for (const auto& plugin : plugins) {
            spelled.emplace(lowered(plugin.name), plugin.name);
        }
        const auto respell = [&](std::string& name) {
            if (const auto found = spelled.find(lowered(name)); found != spelled.end()) {
                name = found->second;
            }
        };
        std::vector<std::vector<FileCell>> files;
        for (const auto& plugin : plugins) {
            if (!plugin.loaded) {
                continue;
            }
            const std::u8string name(plugin.name.begin(), plugin.name.end());
            auto cells = cheats_tools::navigation::readExteriorCells(std::filesystem::path("Data") / name);
            if (!cells) {
                logger::warn("Cells: {} could not be read, its exterior cells are left out", plugin.name);
                continue;
            }
            for (auto& cell : *cells) {
                respell(cell.cell.plugin);
                respell(cell.world.plugin);
            }
            files.push_back(std::move(*cells));
        }
        return files;
    }

    /**
     * A worker: the load order's interiors as the game has them, and its exterior cells with an editor ID, read from the
     * plugins' files, as the game has no exterior cell that is not loaded.
     */
    CellIndex scanCells(const GameCells& game)
    {
        F4CF_PERF_FUNCTION();
        const auto ranks = f4cf::game::getPluginRanks();
        std::vector<std::string> plugins(ranks.size());
        for (const auto& [name, rank] : ranks) {
            plugins[rank] = name;
        }
        std::unordered_map<const RE::TESForm*, std::string> editorIds;
        for (auto& [editorId, form] : f4cf::game::readEditorIds([](const RE::ENUM_FORM_ID type) {
                 return type == RE::ENUM_FORM_ID::kCELL;
             })) {
            editorIds.emplace(form, std::move(editorId));
        }

        std::vector<Cell> cells;
        for (const auto interior : game.interiors) {
            const auto plugin = f4cf::game::getPluginForm(*interior);
            const auto rank = plugin ? ranks.find(plugin->plugin) : ranks.end();
            if (rank == ranks.end()) {
                continue;
            }
            const auto editorId = editorIds.find(interior);
            auto name = f4cf::game::getFormName(*interior);
            const bool nameless = name.empty() && editorId == editorIds.end();
            cells.push_back({ .formId = interior->GetFormID(),
                .plugin = rank->second,
                .localId = plugin->localId,
                .name = std::move(name),
                .editorId = editorId == editorIds.end() ? std::format("{:08X}", interior->GetFormID()) : editorId->second,
                .nameless = nameless });
        }
        const auto interiors = cells.size();

        auto exteriors = cheats_tools::navigation::mergeExteriors(readFiles(f4cf::game::getPlugins()));
        std::unordered_map<std::string, const RE::TESWorldSpace*> worldForms;
        for (const auto world : game.worlds.of<RE::TESWorldSpace>()) {
            if (const auto plugin = f4cf::game::getPluginForm(*world)) {
                worldForms.emplace(std::format("{}:{:X}", plugin->plugin, plugin->localId), world);
            }
        }
        for (auto& world : exteriors.worlds) {
            if (const auto form = worldForms.find(std::format("{}:{:X}", world.plugin, world.localId)); form != worldForms.end()) {
                world.editorId = f4cf::game::gameTextToUtf8(form->second->editorID.c_str());
                world.name = f4cf::game::getFormName(*form->second);
            }
        }
        std::erase_if(exteriors.worlds, [](const CellWorld& world) {
            return world.editorId.empty();
        });
        CellIndex worldsOnly({}, {}, exteriors.worlds);
        const auto data = RE::TESDataHandler::GetSingleton(false);
        for (auto& cell : exteriors.named) {
            const auto world = worldsOnly.worldByForm(cell.world.plugin, cell.world.localId);
            const auto rank = ranks.find(cell.cell.plugin);
            if (!world || rank == ranks.end()) {
                continue;
            }
            cells.push_back({ .formId = data ? data->LookupFormID(cell.cell.localId, cell.cell.plugin) : 0,
                .plugin = rank->second,
                .localId = cell.cell.localId,
                .editorId = std::move(cell.editorId),
                .kind = CellKind::Exterior,
                .world = *world,
                .square = { .x = cell.x, .y = cell.y } });
        }
        logger::info("Cells: {} interiors, {} named exteriors, {} worldspaces", interiors, cells.size() - interiors, exteriors.worlds.size());
        return { std::move(plugins), std::move(cells), std::move(exteriors.worlds) };
    }

    // the load order's cells, read on a worker from the first ask on
    f4cf::common::BackgroundRead<CellIndex> g_cells([] {
        return [game = copyCells()] {
            return scanCells(game);
        };
    });
    bool g_dataLoaded = false;

    /**
     * A form a parameter names as the texts tell it: "0x3C".
     */
    std::string localText(const FormRef& ref)
    {
        return std::format("0x{:X}", ref.localId);
    }

    /**
     * An interior of a parameter as the page lists it, its plugin and form ID while the cells are not read.
     */
    std::string cellName(const FormRef& ref)
    {
        const auto index = cheats_tools::areas::navigation::cellIndex(common::Await::No);
        const auto cell = index ? index->byForm(ref.plugin, ref.localId) : nullptr;
        return cell ? cell->shown() : std::format("{} {}", ref.plugin, localText(ref));
    }

    /**
     * Moves the player into an interior by its form, to its COC marker, else its center, as the console's coc.
     */
    ActionResult goCell(const Params& params)
    {
        if (const auto blocked = cheats_tools::areas::navigation::moveBlocked(); !blocked.empty()) {
            return ActionResult::refused(blocked);
        }
        const auto& ref = params.getForm("cell");
        const auto form = cheats_tools::areas::formOf(ref);
        const auto cell = form ? form->As<RE::TESObjectCELL>() : nullptr;
        if (!cell || !cell->IsInterior()) {
            return ActionResult::refused(common::formatText("navigation.goCell.notFound", localText(ref), ref.plugin));
        }
        const auto name = cellName(ref);
        if (!f4cf::game::movePlayerToCell(*cell)) {
            return ActionResult::failed(common::formatText("navigation.goCell.failed", name));
        }
        logger::info("Navigation: go to cell {} ({} {})", name, ref.plugin, localText(ref));
        return ActionResult::done(common::formatText("navigation.goCell.done", name));
    }

    /**
     * Moves the player to a grid square of a worldspace, its center where none is given, as the console's cow. Refused
     * where no plugin has a cell there: the game would make an empty one.
     */
    ActionResult goSquare(const Params& params)
    {
        if (const auto blocked = cheats_tools::areas::navigation::moveBlocked(); !blocked.empty()) {
            return ActionResult::refused(blocked);
        }
        const auto& ref = params.getForm("worldspace");
        const auto form = cheats_tools::areas::formOf(ref);
        const auto world = form ? form->As<RE::TESWorldSpace>() : nullptr;
        const auto index = cheats_tools::areas::navigation::cellIndex(common::Await::Yes);
        const auto place = index ? index->worldByForm(ref.plugin, ref.localId) : std::nullopt;
        if (!world || !place) {
            return ActionResult::refused(common::formatText("navigation.goSquare.notFound", localText(ref), ref.plugin));
        }
        const Square square{ .x = params.getInt("x"), .y = params.getInt("y") };
        if (!index->worlds()[*place].has(square)) {
            return ActionResult::refused(common::formatText("navigation.goSquare.noCell", index->worlds()[*place].editorId, square.x, square.y));
        }
        const auto name = cheats_tools::areas::navigation::squareName(*index, *place, square);
        if (!f4cf::game::movePlayerToSquare(*world, square.x, square.y)) {
            return ActionResult::failed(common::formatText("navigation.goCell.failed", name));
        }
        logger::info("Navigation: go to {} {}, {} ({})", index->worlds()[*place].editorId, square.x, square.y, name);
        return ActionResult::done(common::formatText("navigation.goCell.done", name));
    }

    /**
     * Why an interior's Go cannot run now, as a favorite asks: its plugin is not loaded, or lacks the cell.
     */
    std::string checkCell(const Params& params)
    {
        const auto& ref = params.getForm("cell");
        const auto form = f4cf::game::findForm(ref.plugin, ref.localId);
        if (form && form->As<RE::TESObjectCELL>()) {
            return {};
        }
        return common::formatText(f4cf::game::findPlugin(ref.plugin) ? "favorites.check.noPlace" : "favorites.check.notLoaded", localText(ref), ref.plugin);
    }

    /**
     * Why a square's Go cannot run now, as a favorite asks: its worldspace's plugin is not loaded, or lacks it.
     */
    std::string checkSquare(const Params& params)
    {
        const auto& ref = params.getForm("worldspace");
        const auto form = f4cf::game::findForm(ref.plugin, ref.localId);
        if (form && form->As<RE::TESWorldSpace>()) {
            return {};
        }
        return common::formatText(f4cf::game::findPlugin(ref.plugin) ? "favorites.check.noPlace" : "favorites.check.notLoaded", localText(ref), ref.plugin);
    }

    /**
     * A square's run by name: its cell's editor ID, else its worldspace's and the square; empty while the cells are not
     * read.
     */
    std::string describeSquare(const Params& params)
    {
        const auto index = cheats_tools::areas::navigation::cellIndex(common::Await::No);
        const auto& ref = params.getForm("worldspace");
        const auto world = index ? index->worldByForm(ref.plugin, ref.localId) : std::nullopt;
        return world ? cheats_tools::areas::navigation::squareName(*index, *world, { .x = params.getInt("x"), .y = params.getInt("y") }) : std::string();
    }
}

namespace cheats_tools::areas::navigation
{
    /**
     * Registers the moves to a cell, each persistent, as they change where the player is.
     */
    void registerCellActions(ActionRegistry& registry)
    {
        registry.add({ .id = GO_CELL,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "cell", .type = ParamType::Form } },
            .run = goCell,
            .minimizesPanel = true,
            .describe =
                [](const Params& params) {
                    return cellName(params.getForm("cell"));
                },
            .check = checkCell });
        registry.add({ .id = GO_SQUARE,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "worldspace", .type = ParamType::Form },
                { .name = "x", .type = ParamType::Int, .defaultValue = Value(0) },
                { .name = "y", .type = ParamType::Int, .defaultValue = Value(0) } },
            .run = goSquare,
            .minimizesPanel = true,
            .describe = describeSquare,
            .check = checkSquare });
    }

    /**
     * The game's data is loaded, so the cells can be read from now.
     */
    void setCellsLoaded()
    {
        g_dataLoaded = true;
    }

    /**
     * The load order's cells, read on a worker from the first ask once the game's data is loaded. Null before that, and
     * while the worker reads them unless the ask waits. Game thread only.
     */
    const CellIndex* cellIndex(const common::Await await)
    {
        return g_dataLoaded ? g_cells.get(await) : nullptr;
    }

    /**
     * What a square of a worldspace is called: its cell's editor ID, else the worldspace's and the square, "Commonwealth
     * 3, 7".
     */
    std::string squareName(const CellIndex& index, const std::size_t world, const Square& square)
    {
        const auto cell = index.at(world, square);
        return cell ? cell->editorId : common::formatText("cells.square", index.worlds()[world].editorId, square.x, square.y);
    }

    /**
     * devbench's `cells`: the cells a query, a plugin and a kind find, as the page lists them, and with `worlds` the
     * worldspaces with their squares' bounds.
     */
    json readCells(const json& args)
    {
        const auto index = cellIndex(common::Await::Yes);
        if (!index) {
            return { { "error", "the game's data is not loaded" } };
        }
        std::optional<std::size_t> plugin;
        if (const auto name = tool::textArg(args, "plugin", ""); !name.empty()) {
            const auto found = std::ranges::find(index->plugins(), name);
            if (found == index->plugins().end()) {
                return { { "error", "no plugin " + name } };
            }
            plugin = static_cast<std::size_t>(found - index->plugins().begin());
        }
        std::optional<CellKind> kind;
        if (const auto id = tool::textArg(args, "type", ""); !id.empty()) {
            const auto found = std::ranges::find(CELL_KIND_IDS, id);
            if (found == CELL_KIND_IDS.end()) {
                return { { "error", "type is interiors or exteriors" } };
            }
            kind = static_cast<CellKind>(found - CELL_KIND_IDS.begin());
        }
        const auto places = index->find(plugin, kind, search::SearchQuery(tool::textArg(args, "query", "")));
        const auto limit = tool::limitArg(args, 1000);
        auto cells = json::array();
        for (std::size_t i = 0; i < places.size() && i < limit; ++i) {
            const auto& cell = index->cells()[places[i]];
            json entry{ { "formId", std::format("{:08X}", cell.formId) },
                { "name", cell.name },
                { "editorId", cell.editorId },
                { "plugin", index->plugins()[cell.plugin] },
                { "localId", std::format("0x{:X}", cell.localId) },
                { "kind", CELL_KIND_IDS[static_cast<std::size_t>(cell.kind)] } };
            if (cell.kind == CellKind::Exterior) {
                entry["worldspace"] = index->worlds()[cell.world].editorId;
                entry["square"] = { cell.square.x, cell.square.y };
            }
            cells.push_back(std::move(entry));
        }
        json answer{ { "total", places.size() },
            { "interiors", index->count(plugin, CellKind::Interior) },
            { "exteriors", index->count(plugin, CellKind::Exterior) },
            { "cells", std::move(cells) } };
        if (tool::flagArg(args, "worlds")) {
            auto worlds = json::array();
            for (const auto& world : index->worlds()) {
                const auto bounds = cheats_tools::navigation::boundsOf(world);
                worlds.push_back({ { "editorId", world.editorId },
                    { "name", world.name },
                    { "plugin", world.plugin },
                    { "localId", std::format("0x{:X}", world.localId) },
                    { "squares", world.squares.size() },
                    { "from", { bounds.least.x, bounds.least.y } },
                    { "to", { bounds.most.x, bounds.most.y } } });
            }
            answer["worldspaces"] = std::move(worlds);
        }
        return answer;
    }
}
