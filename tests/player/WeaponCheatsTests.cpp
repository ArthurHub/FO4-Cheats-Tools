#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "player/WeaponCheats.h"

using namespace cheats_tools::player;

namespace
{
    constexpr float TOLERANCE = 0.0001f;
    // a semi-automatic gun's flags: kNPCsUseAmmo and kHasScope, not kAutomatic
    constexpr WeaponValues SEMI_AUTOMATIC{ .speed = 1.25f, .flags = 0x00200002 };
}

TEST_CASE("Rapid fire doubles a gun's speed and leaves its flags", "[player][weapon]")
{
    const auto changed = changedWeapon(SEMI_AUTOMATIC, true, { .rapidFire = true });
    CHECK_THAT(changed.speed, Catch::Matchers::WithinAbs(2.5f, TOLERANCE));
    CHECK(changed.flags == SEMI_AUTOMATIC.flags);
    CHECK(changesWeapon(SEMI_AUTOMATIC, true, { .rapidFire = true }));
}

TEST_CASE("Automatic sets a gun's automatic flag and keeps the others", "[player][weapon]")
{
    const auto changed = changedWeapon(SEMI_AUTOMATIC, true, { .automatic = true });
    CHECK(changed.flags == (SEMI_AUTOMATIC.flags | AUTOMATIC_FLAG));
    CHECK_THAT(changed.speed, Catch::Matchers::WithinAbs(SEMI_AUTOMATIC.speed, TOLERANCE));
    // a gun that is automatic already is not changed by it
    const WeaponValues automatic{ .speed = 1.0f, .flags = AUTOMATIC_FLAG };
    CHECK_FALSE(changesWeapon(automatic, true, { .automatic = true }));
}

TEST_CASE("A melee weapon is left as it is", "[player][weapon]")
{
    const WeaponCheatsOn all{ .rapidFire = true, .automatic = true, .noRecoil = true };
    const auto changed = changedWeapon(SEMI_AUTOMATIC, false, all);
    CHECK_THAT(changed.speed, Catch::Matchers::WithinAbs(SEMI_AUTOMATIC.speed, TOLERANCE));
    CHECK(changed.flags == SEMI_AUTOMATIC.flags);
    CHECK_FALSE(changesWeapon(SEMI_AUTOMATIC, false, all));
}

TEST_CASE("No recoil alone changes no weapon data", "[player][weapon]")
{
    const WeaponCheatsOn noRecoil{ .noRecoil = true };
    CHECK(noRecoil.any());
    CHECK_FALSE(changesWeapon(SEMI_AUTOMATIC, true, noRecoil));
    CHECK_FALSE(WeaponCheatsOn{}.any());
}
