#pragma once

#include <cstdint>
#include <vector>

#include "areas/LoadOrderIndex.h"
#include "items/ModIndex.h"

namespace cheats_tools::areas::items
{
    FormArrays modForms();
    cheats_tools::items::ModIndex scanMods(const FormArrays& forms);
    std::vector<std::uint32_t> recordSlots(const RE::TESForm& item);
    std::vector<std::uint32_t> recordKeywords(const RE::TESForm& item);
    std::vector<std::uint32_t> keywordsOf(const RE::BGSKeywordForm& keywords);
}
