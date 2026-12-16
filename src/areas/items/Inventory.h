#pragma once

#include <cstdint>
#include <string>
#include <utility>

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
    std::pair<RE::TESAmmo*, int> weaponAmmo(const RE::TESObjectWEAP& weapon, const RE::TBO_InstanceData* instance);
    int roundsOf(const RE::TESAmmo& ammo, int magazine, int magazines);
}
