#pragma once

#include <nlohmann/json.hpp>

namespace cheats_tools::areas::scripts
{
    nlohmann::json scriptsJson(const RE::TESForm& form);
}
