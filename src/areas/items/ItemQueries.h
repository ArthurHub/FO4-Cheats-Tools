#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "items/ItemIndex.h"
#include "items/KeepRule.h"

namespace cheats_tools::areas::items
{
    /**
     * An armor's biped slots (30 to 61) and the race it is made for, its name and form ID; empty for other items.
     */
    struct ArmorFacts
    {
        std::vector<int> slots;
        std::string race;
    };

    /**
     * What the items' devbench queries ask of the game, which the tests give without a game.
     */
    struct ItemQueriesHost
    {
        // the items of the load order, read on the first call; null before the game's data is loaded
        std::function<const cheats_tools::items::ItemIndex*()> index;
        // how many of an item, by its form ID, the player has
        std::function<int(std::uint32_t)> inventoryCount;
        // the editor IDs of an item's keywords, by its form ID
        std::function<std::vector<std::string>(std::uint32_t)> keywords;
        // an armor's biped slots and race, by its form ID
        std::function<ArmorFacts(std::uint32_t)> armor;
        // what the help line says of an item, from its record, and its damage types as the game has them, by its form ID
        std::function<nlohmann::json(std::uint32_t)> stats;
        // every stack of the player's inventory, with why Remove every item keeps it
        std::function<std::vector<cheats_tools::items::ListedStack>()> inventory;
    };

    nlohmann::json itemsQuery(const ItemQueriesHost& host, const nlohmann::json& args);
    nlohmann::json inventoryQuery(const ItemQueriesHost& host);
}
