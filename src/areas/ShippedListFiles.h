#pragma once

#include <array>

#include "actors/CommonNpcs.h"
#include "actors/CompanionsFile.h"
#include "actors/VendorsFile.h"
#include "developer/console/ConsoleShortcuts.h"
#include "files/ShippedListDef.h"
#include "items/ItemKits.h"
#include "player/ReputationFile.h"

namespace cheats_tools::areas
{
    // every list file the DLL ships the defaults of, each stated by its reader: what Mods Config's Add missing entries
    // and Restore go over. A new list is added here.
    inline constexpr std::array SHIPPED_LISTS{ items::KITS_LIST,
        developer::console::SHORTCUTS_LIST,
        actors::COMMON_NPCS_LIST,
        player::REPUTATION_LIST,
        actors::COMPANIONS_LIST,
        actors::VENDORS_LIST };
}
