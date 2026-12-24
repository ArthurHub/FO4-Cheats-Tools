#pragma once

#ifdef ENABLE_FALLOUT_VR

#include "core/common/MatrixUtils.h"
#include "vr/debug/DebugDraw.h"

namespace cheats_tools::areas
{
    /**
     * A base record's object bounds, in its reference's own space and game units: their middle and half their size,
     * `empty` for a record that has none.
     */
    struct ReferenceBounds
    {
        RE::NiPoint3 center;
        RE::NiPoint3 halfSize;
        bool empty = true;
    };

    inline ReferenceBounds boundsOf(const RE::TESBoundObject& base)
    {
        const auto& bounds = base.boundData;
        const RE::NiPoint3 low(bounds.boundMin.x, bounds.boundMin.y, bounds.boundMin.z);
        const RE::NiPoint3 high(bounds.boundMax.x, bounds.boundMax.y, bounds.boundMax.z);
        const auto size = high - low;
        return { .center = (low + high) * 0.5f, .halfSize = size * 0.5f, .empty = size.x <= 0.0f && size.y <= 0.0f && size.z <= 0.0f };
    }

    /**
     * Draws the box of a reference in the world for this frame, in the overlay's layer that is set: its base's bounds
     * turned and scaled with its 3D, or the 3D's culling sphere where the bounds are empty. VR only.
     */
    inline void drawBoundsBox(const RE::NiAVObject& node, const ReferenceBounds& bounds, const debug::Color& color)
    {
        if (bounds.empty) {
            debug::dd().nodeBounds(&node, color);
            return;
        }
        auto transform = node.world;
        transform.translate = common::MatrixUtils::localToWorldPoint(node.world, bounds.center);
        debug::dd().boxObb(transform, bounds.halfSize, false, color);
    }
}

#endif
