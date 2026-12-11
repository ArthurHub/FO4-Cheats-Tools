#pragma once

#include <vector>

namespace cheats_tools::areas::developer::debugviews
{
    /**
     * A reference near the player: its handle, which is resolved again each time it is drawn, and its distance when
     * it was found, in game units.
     */
    struct NearbyReference
    {
        RE::ObjectRefHandle handle;
        float distance = 0.0f;
    };

    /**
     * What a scan of the loaded cells found: the references within the range, in no order, and what it cost.
     */
    struct NearbyScan
    {
        std::vector<NearbyReference> references;
        std::size_t cells = 0;
        std::size_t walked = 0;
        double ms = 0.0;
    };

    NearbyScan scanNearby(const RE::NiPoint3& origin, float radius);
}
