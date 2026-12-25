#pragma once

#include <string>
#include <vector>

#include "ChangesView.h"
#include "actions/ActionRegistry.h"

namespace cheats_tools::tool
{
    class DevBenchTool;
}

// Developer » What changed: the state of the player and the game marked, and what differs since. Game thread only.
namespace cheats_tools::areas::developer::changes
{
    // read-only: keeps the state in memory, a few seconds after the press, pending until then
    inline constexpr auto MARK = "developer.mark";
    // read-only: lists what differs from the mark now
    inline constexpr auto COMPARE = "developer.compare";

    void registerChangesActions(actions::ActionRegistry& registry);
    void addChangesQuery(tool::DevBenchTool& tool);
    void onChangesSessionLoaded();
    ChangesHost changesHost(ui::RowRunner run);
    std::vector<ChangeLine> changesNow();
    std::string markedAt();
}
