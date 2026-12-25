#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "ReferenceSelection.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::debugviews
{
    /**
     * What a physics body is to the collision views, each with a switch of its own: one that never moves, one the physics
     * moves, one the game moves, as a door or a living actor's limbs, and a zone things pass through, whatever moves it.
     */
    enum class CollisionKind : std::uint8_t
    {
        Static,
        Physics,
        Animated,
        Zone
    };

    inline constexpr std::array COLLISION_KINDS{ CollisionKind::Static, CollisionKind::Physics, CollisionKind::Animated, CollisionKind::Zone };

    /**
     * What a collision layer is for, which its color tells.
     */
    enum class LayerGroup : std::uint8_t
    {
        Solid,
        SeeThrough,
        InvisibleWall,
        Loose,
        Actor,
        Zone,
        NoCollision,
        Other
    };

    inline constexpr std::array LAYER_GROUPS{ LayerGroup::Solid,
        LayerGroup::SeeThrough,
        LayerGroup::InvisibleWall,
        LayerGroup::Loose,
        LayerGroup::Actor,
        LayerGroup::Zone,
        LayerGroup::NoCollision,
        LayerGroup::Other };

    LayerGroup layerGroupOf(std::uint32_t layer);
    KindColor layerGroupColor(LayerGroup group);
    std::string_view layerGroupId(LayerGroup group);
    CollisionKind collisionKindOf(bool dynamic, bool keyframed, std::uint32_t layer);
    std::string_view collisionKindId(CollisionKind kind);
}
