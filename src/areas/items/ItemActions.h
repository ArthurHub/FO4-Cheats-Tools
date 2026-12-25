#pragma once

#include <cstdint>

#include "actions/ActionRegistry.h"
#include "core/common/BackgroundRead.h"
#include "items/ItemIndex.h"

namespace cheats_tools::areas::items
{
    // the ids of the Items area's actions
    inline constexpr auto ADD = "items.add";
    inline constexpr auto ADD_EACH = "items.addEach";

    // both's parameter that says where the items go: the player's inventory, or where the player points
    inline constexpr auto TO_PARAM = "to";
    inline constexpr auto TO_INVENTORY = "inventory";
    inline constexpr auto TO_POINTED = "pointed";

    // the most items Add each adds at once
    inline constexpr std::size_t MAX_ADD_EACH = 1000;

    void registerItemActions(actions::ActionRegistry& registry);
    void setGameDataLoaded();
    bool gameDataLoaded();
    const cheats_tools::items::ItemIndex* itemIndex(f4cf::common::Await await);
    int inventoryCount(std::uint32_t formId);
}
