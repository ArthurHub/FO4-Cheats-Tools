#pragma once

#include <string>
#include <vector>

#include "core/game/LoadOrder.h"
#include "items/ItemIndex.h"

namespace cheats_tools::areas::items
{
    f4cf::game::FormArrays itemForms();
    cheats_tools::items::ItemIndex scanItems(const f4cf::game::FormArrays& forms);
    std::vector<int> bipedSlots(const RE::TESForm& form);
    std::string armorRace(const RE::TESForm& form);
    bool flaggedNotPlayable(const RE::TESForm& form);
}
