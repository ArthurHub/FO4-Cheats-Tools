#pragma once

#include <cstdint>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::player
{
    // the cheats that change the weapon in hand, temporary, each with `on`
    inline constexpr auto NO_RECOIL = "player.noRecoil";
    inline constexpr auto RAPID_FIRE = "player.rapidFire";
    inline constexpr auto AUTOMATIC = "player.automatic";

    // how much faster Rapid fire makes a gun fire: every fire rate the game works out divides by the weapon's speed
    // (TESObjectWEAP::GetShotsPerSecond, VR 0x140333360), so its speed is multiplied
    inline constexpr float RAPID_FIRE_MULT = 2.0f;
    // WEAPON_FLAGS::kAutomatic, the flag the game fires a gun automatic by
    inline constexpr std::uint32_t AUTOMATIC_FLAG = 0x00008000;

    /**
     * What the weapon cheats change of a weapon's data: its speed and its flags.
     */
    struct WeaponValues
    {
        float speed = 1.0f;
        std::uint32_t flags = 0;
    };

    /**
     * The weapon cheats that are on.
     */
    struct WeaponCheatsOn
    {
        bool rapidFire = false;
        bool automatic = false;
        bool noRecoil = false;

        bool operator==(const WeaponCheatsOn&) const = default;

        [[nodiscard]] bool any() const
        {
            return rapidFire || automatic || noRecoil;
        }
    };

    /**
     * An aim model's recoil per shot, in degrees, the part No recoil sets to nothing.
     */
    struct AimRecoil
    {
        float minDegPerShot = 0.0f;
        float maxDegPerShot = 0.0f;
    };

    WeaponValues changedWeapon(const WeaponValues& original, bool gun, const WeaponCheatsOn& on);
    bool changesWeapon(const WeaponValues& original, bool gun, const WeaponCheatsOn& on);
}
