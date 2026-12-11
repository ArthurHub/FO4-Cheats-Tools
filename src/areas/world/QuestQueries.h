#pragma once

#include <nlohmann/json.hpp>

namespace cheats_tools::areas::world
{
    nlohmann::json readQuests(const nlohmann::json& args);
}
