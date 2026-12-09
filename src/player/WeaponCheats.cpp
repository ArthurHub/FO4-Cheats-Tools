#include "WeaponCheats.h"

namespace cheats_tools::player
{
    /**
     * A weapon's data as the cheats that are on change it: Rapid fire multiplies a gun's speed, Automatic sets a gun's
     * automatic flag; a melee weapon, a grenade or a mine is left as it is.
     */
    WeaponValues changedWeapon(const WeaponValues& original, const bool gun, const WeaponCheatsOn& on)
    {
        WeaponValues changed = original;
        if (!gun) {
            return changed;
        }
        if (on.rapidFire) {
            changed.speed = original.speed * RAPID_FIRE_MULT;
        }
        if (on.automatic) {
            changed.flags = original.flags | AUTOMATIC_FLAG;
        }
        return changed;
    }

    /**
     * Whether the cheats that are on change a weapon's data at all.
     */
    bool changesWeapon(const WeaponValues& original, const bool gun, const WeaponCheatsOn& on)
    {
        const auto changed = changedWeapon(original, gun, on);
        return changed.flags != original.flags || (on.rapidFire && gun);
    }
}
