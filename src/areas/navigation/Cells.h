#pragma once

#include <string>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "core/common/BackgroundRead.h"
#include "navigation/CellIndex.h"

// The load order's cells, and going to one: an interior by its form, an exterior by its worldspace and grid square. Game
// thread only.
namespace cheats_tools::areas::navigation
{
    void registerCellActions(actions::ActionRegistry& registry);
    void setCellsLoaded();
    const cheats_tools::navigation::CellIndex* cellIndex(f4cf::common::Await await);
    std::string squareName(const cheats_tools::navigation::CellIndex& index, std::size_t world, const cheats_tools::navigation::Square& square);
    nlohmann::json readCells(const nlohmann::json& args);
}
