#pragma once

#include <optional>
#include <vector>

#include "core/game/ScriptValues.h"
#include "target/Inspection.h"

namespace cheats_tools::areas::target
{
    std::optional<std::vector<cheats_tools::target::InspectSection>> inspectTarget();
    std::vector<f4cf::game::AttachedScript> readTargetScripts();
}
