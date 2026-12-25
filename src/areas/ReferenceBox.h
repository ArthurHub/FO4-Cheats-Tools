#pragma once

#include <array>
#include <optional>

namespace cheats_tools::areas
{
    /**
     * The box of a reference in the world: half its size, in the box's own space, and where that space is: turned, scaled
     * and with its zero point at the box's middle.
     */
    struct ReferenceBox
    {
        RE::NiTransform transform;
        RE::NiPoint3 halfSize;
    };

    ReferenceBox boxOfReference(RE::TESObjectREFR& reference);
    ReferenceBox boxAt(const RE::NiPoint3& low, const RE::NiPoint3& high, const RE::NiPoint3& position, float heading);
    std::array<RE::NiPoint3, 8> cornersOf(const ReferenceBox& box);
    bool isUnseen(RE::TESObjectREFR& reference);
    std::optional<float> distanceToBox(const ReferenceBox& box, const RE::NiPoint3& origin, const RE::NiPoint3& direction);

    // the corners a box's twelve edges join, by their places in cornersOf
    inline constexpr std::array<std::array<std::size_t, 2>, 12> BOX_EDGES{
        { { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }, { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } }
    };
}
