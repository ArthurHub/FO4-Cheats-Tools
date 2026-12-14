#pragma once

#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "CommandLine.h"

namespace cheats_tools::tool
{
    class DevBenchTool;
}

namespace cheats_tools::areas::developer::console
{
    std::vector<Offer> gameFormOffers(ParamKind kind, std::string_view typed);
    bool formsRead();
    void addFormsQuery(tool::DevBenchTool& tool);
}
