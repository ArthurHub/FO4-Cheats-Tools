#pragma once

#include <nlohmann/json.hpp>

#include "InventoryView.h"
#include "actions/ActionRegistry.h"

// What the pick carries, an actor or a container: read, equipped and removed. Game thread only.
namespace cheats_tools::areas::target
{
    // persistent, on a stack the pick carries (`item`, the item's form ID in hex, and `stack`, its place among the item's
    // stacks): the picked actor holds or wears it, and the pick has it no more
    inline constexpr auto EQUIP_ITEM = "target.equipItem";
    inline constexpr auto REMOVE_ITEM = "target.removeItem";

    void registerInventoryActions(actions::ActionRegistry& registry);
    InventoryHost inventoryHost(ui::RowRunner run);
    nlohmann::json readInventory(const nlohmann::json& args);
}
