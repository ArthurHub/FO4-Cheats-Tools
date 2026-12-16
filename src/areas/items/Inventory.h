#pragma once

#include <cstdint>
#include <string>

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
    Added addItem(RE::PlayerCharacter& player, RE::TESBoundObject& object, std::uint32_t count);
}
