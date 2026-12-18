#include <catch2/catch_test_macros.hpp>

#include "debugviews/HitLog.h"

using namespace cheats_tools::debugviews;

namespace
{
    Hit pellet(const double time, const int bodyPart = 0, const std::string& limb = "torso")
    {
        return { .attacker = 0x14,
            .target = 0xFF001567,
            .dealt = true,
            .health = 6.96f,
            .total = 7.03f,
            .resisted = 0.07f,
            .bodyPart = bodyPart,
            .limb = limb,
            .partName = "Torso",
            .time = time };
    }
}

TEST_CASE("HitLog: a shot's pellets within the window are one hit, their damage summed and counted")
{
    HitLog log;
    for (int i = 0; i < 5; ++i) {
        log.add(pellet(1.0 + i * 0.01));
    }

    REQUIRE(log.hits().size() == 1);
    CHECK(log.hits().front().count == 5);
    CHECK(log.hits().front().health > 34.7f);
    CHECK(log.hits().front().health < 34.9f);
    CHECK(log.hits().front().bodyPart == 0);
    CHECK(log.hits().front().limb == "torso");
}

TEST_CASE("HitLog: pellets on different limbs keep no limb nor its multiplier, and a critical one marks the hit")
{
    HitLog log;
    auto head = pellet(1.0, 1, "head");
    head.partMult = 2.0f;
    log.add(head);
    auto critical = pellet(1.02, 6, "leftArm");
    critical.critical = true;
    log.add(critical);

    REQUIRE(log.hits().size() == 1);
    CHECK(log.hits().front().bodyPart == NO_BODY_PART);
    CHECK(log.hits().front().limb.empty());
    CHECK(log.hits().front().partName.empty());
    CHECK(log.hits().front().partMult > 0.99f);
    CHECK(log.hits().front().partMult < 1.01f);
    CHECK(log.hits().front().critical);
}

TEST_CASE("HitLog: merged pellets sum their physical and limb damage, keep the highest multipliers and drop a weapon they differ in")
{
    HitLog log;
    auto first = pellet(1.0);
    first.physical = 7.0f;
    first.limbDamage = 10.0f;
    first.criticalMult = 2.0f;
    first.weapon = 0x1;
    first.weaponName = "Combat Shotgun";
    auto second = first;
    second.time = 1.02;
    second.sneakMult = 3.0f;
    log.add(first);
    log.add(second);

    REQUIRE(log.hits().size() == 1);
    const auto& hit = log.hits().front();
    CHECK(hit.physical > 13.9f);
    CHECK(hit.limbDamage > 19.9f);
    CHECK(hit.criticalMult > 1.9f);
    CHECK(hit.sneakMult > 2.9f);
    CHECK(hit.weaponName == "Combat Shotgun");

    auto other = first;
    other.time = 1.04;
    other.weapon = 0x2;
    other.weaponName = "Pipe Pistol";
    log.add(other);
    REQUIRE(log.hits().size() == 1);
    CHECK(log.hits().front().weapon == 0);
    CHECK(log.hits().front().weaponName.empty());
}

TEST_CASE("HitLog: a hit after the window, by another attacker or on another target is a hit of its own, the newest first")
{
    HitLog log;
    log.add(pellet(1.0));
    log.add(pellet(1.5));
    auto other = pellet(1.51);
    other.target = 0xFF001568;
    log.add(other);

    REQUIRE(log.hits().size() == 3);
    CHECK(log.hits().front().target == 0xFF001568);
}

TEST_CASE("HitLog: a hit whose label has shown takes no more hits")
{
    HitLog log;
    log.add(pellet(1.0));
    log.hits().front().labelShown = true;
    log.add(pellet(1.05));

    CHECK(log.hits().size() == 2);
}

TEST_CASE("HitLog: the last 20 hits are kept")
{
    HitLog log;
    for (int i = 0; i < 25; ++i) {
        log.add(pellet(i * 1.0));
    }

    REQUIRE(log.hits().size() == HITS_KEPT);
    CHECK(log.hits().front().time == 24.0);
}

TEST_CASE("HitLog: the merge window closes 0.1 seconds after a hit's first")
{
    const auto hit = pellet(1.0);
    CHECK_FALSE(mergeWindowClosed(hit, 1.05));
    CHECK(mergeWindowClosed(hit, 1.2));
}

TEST_CASE("HitLog: a damage type's id is its editor ID without the game's dt, lower case first")
{
    CHECK(damageTypeId("dtEnergy") == "energy");
    CHECK(damageTypeId("dtRadiationExposure") == "radiationExposure");
    CHECK(damageTypeId("ModDamageType") == "modDamageType");
    CHECK(damageTypeId("dt").empty() == false);
}

TEST_CASE("HitLog: merged hits sum their typed damage by kind, a new kind after the others")
{
    HitLog log;
    auto first = pellet(1.0);
    first.typed = { { .kind = "energy", .amount = 10.0f } };
    auto second = pellet(1.02);
    second.typed = { { .kind = "energy", .amount = 4.0f }, { .kind = "radiation", .amount = 3.0f } };
    log.add(first);
    log.add(second);

    REQUIRE(log.hits().size() == 1);
    const auto& typed = log.hits().front().typed;
    REQUIRE(typed.size() == 2);
    CHECK(typed[0].kind == "energy");
    CHECK(typed[0].amount > 13.9f);
    CHECK(typed[0].amount < 14.1f);
    CHECK(typed[1].kind == "radiation");
}
