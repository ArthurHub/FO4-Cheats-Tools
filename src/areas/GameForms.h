#pragma once

#include <string>
#include <unordered_map>

#include "actions/Action.h"

namespace cheats_tools::areas
{
    std::unordered_map<std::string, std::size_t> pluginRanks(RE::TESDataHandler& dataHandler);
    RE::TESForm* formOf(const actions::FormRef& ref);
}
