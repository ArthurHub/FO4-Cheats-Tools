#pragma once

#include <filesystem>

#include "ItemKits.h"
#include "actions/ActionRegistry.h"

namespace cheats_tools::areas::items
{
    // the ids of Items » Bulk adds' actions
    inline constexpr auto ADD_COMPONENTS = "items.addComponents";
    inline constexpr auto ADD_CAPS = "items.addCaps";
    inline constexpr auto ADD_KEYS = "items.addKeys";
    inline constexpr auto ADD_MAGAZINES = "items.addMagazines";
    inline constexpr auto ADD_BOBBLEHEADS = "items.addBobbleheads";
    inline constexpr auto ADD_AMMO = "items.addAmmo";
    inline constexpr auto ADD_KIT = "items.addKit";

    // items.addAmmo's weapons: the one in hand, or every one carried
    inline constexpr auto AMMO_HELD = "held";
    inline constexpr auto AMMO_CARRIED = "carried";

    void registerBulkActions(actions::ActionRegistry& registry, const std::filesystem::path& kitsFile);
}
