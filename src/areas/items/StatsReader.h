#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "items/ItemStats.h"

namespace cheats_tools::areas::items
{
    /**
     * A damage type as the game has it, for devbench: its form ID, its resistance's name, and the kind the texts know it by.
     */
    struct DamageTypeFacts
    {
        std::uint32_t formId = 0;
        std::string resistance;
        std::string id;
        std::uint32_t amount = 0;
    };

    std::string damageKindOf(const RE::TESForm& type, const RE::TESForm* weapon);
    cheats_tools::items::ItemStats readItemStats(const RE::TESForm& form);
    std::vector<DamageTypeFacts> damageTypeFacts(const RE::TESForm& form);
}
