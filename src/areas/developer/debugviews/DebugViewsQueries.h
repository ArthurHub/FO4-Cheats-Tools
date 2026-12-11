#pragma once

#include <nlohmann/json.hpp>

namespace cheats_tools::tool
{
    class DevBenchTool;
}

namespace cheats_tools::areas::developer::debugviews
{
    void addDebugViewsQuery(tool::DevBenchTool& tool);
    void onDebugViewsFrameUpdate();
    void onDebugViewsSessionLoaded();
    nlohmann::json readDebugViews(const nlohmann::json& args);
}
