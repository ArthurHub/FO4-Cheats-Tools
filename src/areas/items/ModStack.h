#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "items/ModIndex.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::areas::items
{
    /**
     * A mod of an item's instance as the game holds it: the mod's form ID, its index and rank, and whether it is
     * disabled, which leaves it out of the mods attached.
     */
    struct InstanceMod
    {
        std::uint32_t formId = 0;
        int index = 0;
        int rank = 0;
        bool disabled = false;
    };

    /**
     * A weapon or armor stack of the player's inventory, as Items » Mods and devbench's mods read it: its item's form
     * ID, plugin and local form ID, its place in the item's chain of stacks and how many it holds, its name as the game
     * shows the instance and its record's name, an armor's biped slots (30 to 61), whether it is equipped (held for a
     * weapon, worn for an armor) and a power armor piece, what the mod index asks of it, its legendary effect (0 for
     * none), and its instance's mods as the game holds them, with how many of them the game no longer finds as a mod
     * (`deadMods`: a form ID of 0, as a plugin no longer loaded leaves one), which a write moves to the end of the list
     * first.
     */
    struct ModStack
    {
        std::uint32_t formId = 0;
        std::string plugin;
        std::uint32_t localId = 0;
        std::uint32_t stack = 0;
        std::uint32_t count = 1;
        std::string name;
        std::string baseName;
        std::vector<int> bipedSlots;
        bool equipped = false;
        bool powerArmor = false;
        cheats_tools::items::ModTarget target;
        std::uint32_t legendary = 0;
        std::vector<InstanceMod> instance;
        std::uint32_t deadMods = 0;

        [[nodiscard]] bool held() const
        {
            return equipped && target.kind == cheats_tools::items::ItemType::Weapon;
        }

        [[nodiscard]] bool worn() const
        {
            return equipped && target.kind == cheats_tools::items::ItemType::Armor;
        }
    };
}
