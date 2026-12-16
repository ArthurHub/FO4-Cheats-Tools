#pragma once

#include <string>
#include <vector>

#include "areas/LoadOrderIndex.h"
#include "items/ItemIndex.h"

namespace cheats_tools::areas::items
{
    FormArrays itemForms();
    cheats_tools::items::ItemIndex scanItems(const FormArrays& forms);
    std::vector<std::string> keywordIds(const RE::TESForm& form);
    std::vector<int> bipedSlots(const RE::TESForm& form);
    std::string armorRace(const RE::TESForm& form);
    bool flaggedNotPlayable(const RE::TESForm& form);
}
