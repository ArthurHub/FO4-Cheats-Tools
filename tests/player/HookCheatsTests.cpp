#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <set>
#include <string>

#include "player/HookCheats.h"

using namespace cheats_tools::player;

namespace
{
    constexpr std::uint32_t CONE_OF_FIRE_MULT = 0x86;
    constexpr std::uint32_t SPELL_DURATION = 0x1E;
    constexpr std::uint32_t VATS_CRITICAL_COUNT = 0x6E;
    // the engine's table holds the entry points below this
    constexpr std::uint32_t ENTRY_POINT_COUNT = 0x9E;
    constexpr float TOLERANCE = 0.0001f;

    bool hasCheat(const std::vector<const HookCheat*>& cheats, const std::string_view id)
    {
        return std::ranges::any_of(cheats, [&](const HookCheat* cheat) {
            return cheat->id == id;
        });
    }

    const HookResult& resultOf(const std::string_view id, const std::uint32_t entryPoint)
    {
        const auto cheat = findHookCheat(id);
        REQUIRE(cheat);
        const auto found = std::ranges::find(cheat->results, entryPoint, &HookResult::entryPoint);
        REQUIRE(found != cheat->results.end());
        return *found;
    }
}

TEST_CASE("Each hook cheat has its own entry points, in the engine's table", "[player][hook]")
{
    std::set<std::string_view> ids;
    std::set<std::uint32_t> entryPoints;
    for (const auto& cheat : hookCheats()) {
        INFO(cheat.id);
        CHECK(cheat.id.starts_with("player."));
        CHECK(ids.insert(cheat.id).second);
        CHECK_FALSE(cheat.results.empty());
        for (const auto& result : cheat.results) {
            CHECK(result.entryPoint < ENTRY_POINT_COUNT);
            // two cheats on one entry point would turn each other off
            CHECK(entryPoints.insert(result.entryPoint).second);
        }
    }
    CHECK(ids.size() == 9);
}

TEST_CASE("VR has every hook cheat but no spread and no sway", "[player][hook]")
{
    const auto flat = hookCheatsFor(false);
    const auto vr = hookCheatsFor(true);
    CHECK(flat.size() == hookCheats().size());
    CHECK(hasCheat(flat, NO_SPREAD));
    CHECK(hasCheat(flat, NO_SWAY));
    CHECK_FALSE(hasCheat(vr, NO_SPREAD));
    CHECK_FALSE(hasCheat(vr, NO_SWAY));
    CHECK(vr.size() == flat.size() - 2);
    CHECK(hasCheat(vr, PERFECT_STEALTH));
}

TEST_CASE("No spread is read at equip, so its toggle equips the weapon again", "[player][hook]")
{
    const auto cheat = findHookCheat(NO_SPREAD);
    REQUIRE(cheat);
    CHECK(cheat->atEquip);
    CHECK(cheat->flatOnly);
    CHECK_THAT(resultOf(NO_SPREAD, CONE_OF_FIRE_MULT).value, Catch::Matchers::WithinAbs(0.0f, TOLERANCE));
    for (const auto& other : hookCheats()) {
        if (other.id != NO_SPREAD) {
            CHECK_FALSE(other.atEquip);
        }
    }
}

TEST_CASE("More stored criticals has the player read its perk entries again", "[player][hook]")
{
    for (const auto& cheat : hookCheats()) {
        INFO(cheat.id);
        CHECK(cheat.atPerkUpdate == (cheat.id == MORE_STORED_CRITICALS));
    }
}

TEST_CASE("A magnitude's result follows the config", "[player][hook]")
{
    const Magnitudes magnitudes{ .chemDuration = 25, .storedCriticals = 9999 };
    CHECK_THAT(resultValue(resultOf(LONGER_CHEMS, SPELL_DURATION), magnitudes), Catch::Matchers::WithinAbs(25.0f, TOLERANCE));
    CHECK_THAT(resultValue(resultOf(MORE_STORED_CRITICALS, VATS_CRITICAL_COUNT), magnitudes), Catch::Matchers::WithinAbs(9999.0f, TOLERANCE));
    const auto& fixed = resultOf(PERFECT_STEALTH, 0x80);
    CHECK_THAT(resultValue(fixed, magnitudes), Catch::Matchers::WithinAbs(fixed.value, TOLERANCE));
}

TEST_CASE("A magnitude off its stops takes the nearest", "[player][hook]")
{
    CHECK(nearestStop(CHEM_DURATION_STOPS, 5) == 5);
    CHECK(nearestStop(CHEM_DURATION_STOPS, 0) == 5);
    CHECK(nearestStop(CHEM_DURATION_STOPS, 30) == 25);
    CHECK(nearestStop(CHEM_DURATION_STOPS, 1000) == 100);
    // as near to both: the lower
    CHECK(nearestStop(CHEM_DURATION_STOPS, 75) == 50);
    CHECK(nearestStop(STORED_CRITICALS_STOPS, 55) == 25);
    CHECK(nearestStop(STORED_CRITICALS_STOPS, 5000) == 1000);
    CHECK(nearestStop(STORED_CRITICALS_STOPS, -3) == 4);
    CHECK(std::ranges::find(CHEM_DURATION_STOPS, CHEM_DURATION_DEFAULT) != CHEM_DURATION_STOPS.end());
    CHECK(std::ranges::find(STORED_CRITICALS_STOPS, STORED_CRITICALS_DEFAULT) != STORED_CRITICALS_STOPS.end());
}

TEST_CASE("Longer chems multiplies a chem's spell duration alone", "[player][hook]")
{
    const auto& result = resultOf(LONGER_CHEMS, SPELL_DURATION);
    CHECK(result.mode == ResultMode::Multiply);
    CHECK(result.condition == ResultCondition::ChemSpell);
    // every other result is written over the game's, at every call
    for (const auto& cheat : hookCheats()) {
        for (const auto& other : cheat.results) {
            if (cheat.id != LONGER_CHEMS) {
                CHECK(other.mode == ResultMode::Set);
                CHECK(other.condition == ResultCondition::Always);
            }
        }
    }
}
