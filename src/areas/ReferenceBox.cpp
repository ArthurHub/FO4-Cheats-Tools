#include "ReferenceBox.h"

#include <cmath>

#include "core/common/MatrixUtils.h"
#include "pointing/Pointing.h"

using f4cf::common::MatrixUtils;

namespace
{
    // half the size of the box of a thing with no size of its own, as an XMarker, in game units
    constexpr float MARKER_HALF_SIZE = 16.0f;

    bool hasSize(const RE::NiPoint3& halfSize)
    {
        return halfSize.x > 0.0f || halfSize.y > 0.0f || halfSize.z > 0.0f;
    }

    /**
     * The half size of a reference's own primitive, as a trigger volume's; none for one without.
     */
    std::optional<RE::NiPoint3> primitiveHalfSize(RE::TESObjectREFR& reference)
    {
        const auto primitive = reference.extraList ? reference.extraList->GetPrimitive() : nullptr;
        if (!primitive || !hasSize(primitive->radii)) {
            return std::nullopt;
        }
        const auto& radii = primitive->radii;
        return *primitive->type == RE::BGSPrimitive::PRIMITIVE_TYPE::kSphere ? RE::NiPoint3(radii.x, radii.x, radii.x) : radii;
    }
}

namespace cheats_tools::areas
{
    /**
     * A reference's box: a volume's its own primitive's, any other's its bounds, an actor's those of its skeleton, else its
     * record's; turned and scaled as its 3D, or as its data where it has none. A small cube where it has no size.
     */
    ReferenceBox boxOfReference(RE::TESObjectREFR& reference)
    {
        ReferenceBox box{ .halfSize = RE::NiPoint3(MARKER_HALF_SIZE, MARKER_HALF_SIZE, MARKER_HALF_SIZE) };
        const auto node = reference.Get3D();
        if (node) {
            box.transform = node->world;
        } else {
            reference.GetTransform(box.transform);
        }
        if (const auto primitive = primitiveHalfSize(reference)) {
            box.halfSize = *primitive;
            return box;
        }
        if (!reference.GetObjectReference()) {
            return box;
        }
        const auto low = reference.GetBoundMin();
        const auto high = reference.GetBoundMax();
        if (const auto halfSize = (high - low) * 0.5f; hasSize(halfSize)) {
            box.halfSize = halfSize;
            box.transform.translate = MatrixUtils::localToWorldPoint(box.transform, (low + high) * 0.5f);
        } else if (node && node->worldBound.fRadius > 0.0f) {
            // a mesh whose record has no bounds: a cube around its culling sphere
            const float radius = node->worldBound.fRadius;
            box = { .halfSize = RE::NiPoint3(radius, radius, radius) };
            box.transform.translate = node->worldBound.center;
        }
        return box;
    }

    /**
     * The box of what would be placed at a position, facing a heading in radians clockwise from the north, by its record's
     * bounds; a small cube standing on the position where it has none, as a light.
     */
    ReferenceBox boxAt(const RE::NiPoint3& low, const RE::NiPoint3& high, const RE::NiPoint3& position, const float heading)
    {
        ReferenceBox box;
        const float sin = std::sin(heading);
        const float cos = std::cos(heading);
        box.transform.rotate = MatrixUtils::getMatrix(cos, sin, 0.0f, -sin, cos, 0.0f, 0.0f, 0.0f, 1.0f);
        box.transform.translate = position;
        box.transform.scale = 1.0f;
        auto middle = (low + high) * 0.5f;
        box.halfSize = (high - low) * 0.5f;
        if (!hasSize(box.halfSize)) {
            box.halfSize = RE::NiPoint3(MARKER_HALF_SIZE, MARKER_HALF_SIZE, MARKER_HALF_SIZE);
            middle = RE::NiPoint3(0.0f, 0.0f, MARKER_HALF_SIZE);
        }
        box.transform.translate = MatrixUtils::localToWorldPoint(box.transform, middle);
        return box;
    }

    /**
     * A box's corners in the world, each axis of the box a bit of the corner's place.
     */
    std::array<RE::NiPoint3, 8> cornersOf(const ReferenceBox& box)
    {
        std::array<RE::NiPoint3, 8> corners;
        for (std::size_t place = 0; place < corners.size(); ++place) {
            const RE::NiPoint3 local((place & 1) != 0 ? box.halfSize.x : -box.halfSize.x,
                (place & 2) != 0 ? box.halfSize.y : -box.halfSize.y,
                (place & 4) != 0 ? box.halfSize.z : -box.halfSize.z);
            corners[place] = MatrixUtils::localToWorldPoint(box.transform, local);
        }
        return corners;
    }

    /**
     * Whether the player sees nothing of a reference that is in the world: a marker, a volume, one whose mesh is hidden or
     * only an effect's, or part of the cell's precombined mesh.
     */
    bool isUnseen(RE::TESObjectREFR& reference)
    {
        if (reference.IsDisabled() || reference.IsDeleted()) {
            return false;
        }
        const auto node = reference.Get3D();
        return !node || node->GetAppCulled() || reference.IsMarker() || primitiveHalfSize(reference).has_value();
    }

    /**
     * How far along a ray in the world it comes into the box, in game units; none where it misses it or starts in it.
     */
    std::optional<float> distanceToBox(const ReferenceBox& box, const RE::NiPoint3& origin, const RE::NiPoint3& direction)
    {
        const auto start = MatrixUtils::worldToLocalPoint(box.transform, origin);
        const auto along = MatrixUtils::worldToLocalPoint(box.transform, origin + direction) - start;
        return cheats_tools::pointing::distanceToBox({ start.x, start.y, start.z }, { along.x, along.y, along.z }, { box.halfSize.x, box.halfSize.y, box.halfSize.z });
    }
}
