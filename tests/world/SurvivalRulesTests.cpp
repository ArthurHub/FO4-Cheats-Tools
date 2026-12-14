#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "world/SurvivalRules.h"

using namespace cheats_tools::world;

namespace
{
    const SurvivalRule& rule(const std::string_view id)
    {
        return *std::ranges::find(SURVIVAL_RULES, id, &SurvivalRule::id);
    }
}

TEST_CASE("SurvivalRules: a rule that forbids is on where its global is 0, encumbrance effects where it is 1")
{
    CHECK(ruleGlobalValue(rule("fastTravel"), true) == 0.0f);
    CHECK(ruleGlobalValue(rule("fastTravel"), false) == 1.0f);
    CHECK(ruleGlobalValue(rule("encumbranceEffects"), true) == 1.0f);
    CHECK(ruleOn(rule("stimpaksHealLimbs"), 0.0f));
    CHECK_FALSE(ruleOn(rule("companionsHeal"), 1.0f));
    CHECK(ruleOn(rule("encumbranceEffects"), 1.0f));
}

TEST_CASE("SurvivalRules: each rule's default is how Survival plays it, every global at 1")
{
    for (const auto& each : SURVIVAL_RULES) {
        CHECK(ruleGlobalValue(each, each.survivalDefault) == 1.0f);
        CHECK(ruleOn(each, ruleGlobalValue(each, true)));
        CHECK_FALSE(ruleOn(each, ruleGlobalValue(each, false)));
    }
}

TEST_CASE("SurvivalRules: the config sets a rule only where it differs from how Survival plays it")
{
    std::array<bool, SURVIVAL_RULES.size()> config{};
    for (std::size_t place = 0; place < SURVIVAL_RULES.size(); ++place) {
        config[place] = SURVIVAL_RULES[place].survivalDefault;
    }
    CHECK_FALSE(anyRuleSet(config));

    for (std::size_t place = 0; place < SURVIVAL_RULES.size(); ++place) {
        auto one = config;
        one[place] = !one[place];
        CHECK(anyRuleSet(one));
    }
}

TEST_CASE("SurvivalRules: the respawn days are the game's hours times the multiplier, and back")
{
    CHECK(respawnDays(168, 1.0f) == Catch::Approx(7.0f));
    CHECK(respawnDays(168, 5.0f) == Catch::Approx(35.0f));
    CHECK(respawnDays(480, 4.0f) == Catch::Approx(80.0f));
    CHECK(*respawnMultiplier(14.0f, 168) == Catch::Approx(2.0f));
    CHECK_FALSE(respawnMultiplier(7.0f, 0));
}

TEST_CASE("SurvivalRules: the defaults are the mode's, and the stops hold both modes'")
{
    CHECK(defaultRespawnDays(168, false, false) == Catch::Approx(7.0f));
    CHECK(defaultRespawnDays(480, false, true) == Catch::Approx(20.0f));
    CHECK(defaultRespawnDays(168, true, false) == Catch::Approx(35.0f));
    CHECK(defaultRespawnDays(480, true, true) == Catch::Approx(80.0f));
    for (const int days : { 7, 20, 35, 80 }) {
        CHECK(std::ranges::find(RESPAWN_DAY_STOPS, days) != RESPAWN_DAY_STOPS.end());
    }
}
