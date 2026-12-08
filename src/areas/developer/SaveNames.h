#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::areas::developer
{
    // the most UTF-8 characters a save's name has, as the Name field takes them
    inline constexpr std::size_t SAVE_NAME_MAX_LENGTH = 40;

    std::string cleanSaveName(std::string_view name);
    std::string uniqueSaveName(const std::vector<std::string>& saves, std::string_view name, std::string_view playerId);
}
