#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::items
{
    /**
     * A damage or a resistance of a type other than physical: its type, by the id its editor ID gives
     * (debugviews::damageTypeId: dtEnergy is energy), which the panel's texts name (`damageType.<id>`); and its amount.
     */
    struct TypedAmount
    {
        std::string type;
        std::uint32_t amount = 0;
    };

    /**
     * What the item browser's help line says of an item, from its record alone, before the mods it comes with change it:
     * a weapon's physical damage, its other damage by type and its ammo; an armor's rating and its other resistances by
     * type; any item's weight and value; and the names of the mods a weapon or an armor comes with, its default
     * template's, in their order.
     */
    struct ItemStats
    {
        std::optional<std::uint32_t> damage;
        std::vector<TypedAmount> damages;
        std::string ammo;
        std::optional<std::uint32_t> armorRating;
        std::vector<TypedAmount> resistances;
        float weight = 0.0f;
        std::int32_t value = 0;
        std::vector<std::string> mods;
    };
}
