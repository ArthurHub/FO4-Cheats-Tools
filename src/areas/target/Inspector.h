#pragma once

#include <optional>
#include <vector>

#include "target/Inspection.h"

namespace cheats_tools::areas::target
{
    std::optional<std::vector<cheats_tools::target::InspectSection>> inspectTarget();
}
