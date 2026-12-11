#include "NearbyReferences.h"

#include <chrono>
#include <unordered_set>

namespace
{
    using cheats_tools::areas::developer::debugviews::NearbyScan;

    /**
     * Adds the cell's references within the range to the scan, read under the cell's lock as the game walks them. The
     * player and a reference already seen are left out.
     */
    void walkCell(RE::TESObjectCELL& cell, const RE::NiPoint3& origin, const float radiusSq, const RE::TESObjectREFR* player, NearbyScan& scan,
        std::unordered_set<const RE::TESObjectREFR*>& seen)
    {
        ++scan.cells;
        cell.CellRefLockEnter();
        for (const auto& ref : cell.references) {
            ++scan.walked;
            if (!ref || ref.get() == player) {
                continue;
            }
            const auto& at = ref->data.location;
            const float dx = at.x - origin.x;
            const float dy = at.y - origin.y;
            const float dz = at.z - origin.z;
            const float distanceSq = dx * dx + dy * dy + dz * dz;
            if (distanceSq <= radiusSq && seen.insert(ref.get()).second) {
                scan.references.push_back({ .handle = ref->GetHandle(), .distance = std::sqrt(distanceSq) });
            }
        }
        cell.CellRefLockLeave();
    }
}

namespace cheats_tools::areas::developer::debugviews
{
    /**
     * The references of the loaded cells within the radius of the origin: an interior's own cell; in an exterior, every
     * cell of the worldspace in the player's cell's state (the loaded grid, 25 cells at uGridsToLoad 5) and the
     * worldspace's persistent cell, which holds its persistent references wherever they stand. An exterior walks some
     * 38,000 references in half a millisecond, so a scan runs a few times a second, not each frame. The player is left out; what else is left out is the selection's.
     */
    NearbyScan scanNearby(const RE::NiPoint3& origin, const float radius)
    {
        const auto start = std::chrono::steady_clock::now();
        NearbyScan scan;
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto cell = player ? player->GetParentCell() : nullptr;
        if (!cell) {
            return scan;
        }
        const float radiusSq = radius * radius;
        // a persistent reference of a loaded cell is in that cell's list and in the persistent cell's too
        std::unordered_set<const RE::TESObjectREFR*> seen;
        if (cell->IsInterior()) {
            walkCell(*cell, origin, radiusSq, player, scan, seen);
        } else if (const auto world = cell->worldSpace) {
            // the loaded grid is the worldspace's attached cells
            for (const auto& [key, loaded] : world->cellMap) {
                if (loaded && loaded->cellState == RE::TESObjectCELL::CELL_STATE::kAttached) {
                    walkCell(*loaded, origin, radiusSq, player, scan, seen);
                }
            }
            if (world->persistentCell) {
                walkCell(*world->persistentCell, origin, radiusSq, player, scan, seen);
            }
        }
        scan.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        return scan;
    }
}
