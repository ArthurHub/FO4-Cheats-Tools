#pragma once

#include <string_view>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::debugviews
{
    bool isDrawnBone(std::string_view name);
}
