#pragma once

#include <cstdint>
#include <string>

namespace f4cf::game
{
    class InventoryStack;
}

namespace cheats_tools::areas::items
{
    /**
     * What an add gave: how many of the item the player has then, and the ammo that came with a weapon.
     */
    struct Added
    {
        std::uint32_t have = 0;
        std::string ammoName;
        int ammoCount = 0;
        int magazine = 0;
    };

    std::string itemName(const RE::TESForm& form);
    std::string itemName(const f4cf::game::InventoryStack& stack);
    Added addItem(RE::PlayerCharacter& player, RE::TESBoundObject& object, std::uint32_t count);
}
