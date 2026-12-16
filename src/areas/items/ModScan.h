#pragma once

#include <cstdint>
#include <vector>

#include "core/game/LoadOrder.h"
#include "items/ModIndex.h"

namespace cheats_tools::areas::items
{
    f4cf::game::FormArrays modForms();
    cheats_tools::items::ModIndex scanMods(const f4cf::game::FormArrays& forms);
    std::vector<std::uint32_t> recordSlots(const RE::TESForm& item);
    std::vector<std::uint32_t> recordKeywords(const RE::TESForm& item);
    std::vector<std::uint32_t> keywordsOf(const RE::BGSKeywordForm& keywords);
}
