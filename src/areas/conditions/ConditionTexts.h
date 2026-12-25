#pragma once

#include <string>

#include "core/game/ConditionLines.h"

namespace cheats_tools::areas::conditions
{
    std::string wordText(bool first, bool orBefore);
    std::string subjectText(const f4cf::game::ConditionLine& line);
    std::string needText(f4cf::game::ConditionNeed need);
    std::string resultText(f4cf::game::ConditionResult result);
}
