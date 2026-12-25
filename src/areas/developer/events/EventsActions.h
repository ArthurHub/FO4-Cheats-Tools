#pragma once

#include <deque>
#include <string>

#include "actions/ActionRegistry.h"
#include "events/EventLog.h"

namespace cheats_tools::tool
{
    class DevBenchTool;
}

namespace cheats_tools::areas::developer::events
{
    // the switch that watches the game's events
    inline constexpr auto WATCH = "developer.watchEvents";

    void registerEventsActions(actions::ActionRegistry& registry);
    void addEventsQuery(tool::DevBenchTool& tool);
    void onEventsSessionLoaded();

    bool watchesGroup(cheats_tools::events::EventGroup group);
    void setWatchesGroup(cheats_tools::events::EventGroup group, bool on);
    bool watchesTargetOnly();
    void setWatchesTargetOnly(bool on);

    const std::deque<cheats_tools::events::EventLine>& eventLines();
    void clearEvents();
    std::string timeText(const cheats_tools::events::EventLine& line);
    std::string lineHelp(const cheats_tools::events::EventLine& line);
}
