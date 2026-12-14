#pragma once

#include <nlohmann/json.hpp>

#include "CommandTable.h"

namespace cheats_tools::tool
{
    class DevBenchTool;
}

namespace cheats_tools::areas::developer::console
{
    const CommandTable& gameCommands();
    nlohmann::json readCommandsJson(const nlohmann::json& args);
    void addCommandsQuery(tool::DevBenchTool& tool);
}
