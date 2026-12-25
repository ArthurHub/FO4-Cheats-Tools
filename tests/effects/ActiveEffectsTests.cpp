#include <catch2/catch_test_macros.hpp>

#include "effects/ActiveEffects.h"

using namespace cheats_tools;
using namespace cheats_tools::effects;

TEST_CASE("ActiveEffects: the time an effect has left, and how it is written")
{
    CHECK_FALSE(secondsLeft(0.0f, 12.0f));
    CHECK_FALSE(secondsLeft(863999936.0f, 12.0f));
    REQUIRE(secondsLeft(10.0f, 4.0f));
    CHECK(timeText(*secondsLeft(10.0f, 4.0f)) == "6 s");
    CHECK(timeText(*secondsLeft(10.0f, 12.0f)) == "0 s");
    CHECK(timeText(0.2f) == "1 s");
    CHECK(timeText(59.5f) == "1:00");
    CHECK(timeText(185.0f) == "3:05");
    CHECK(timeText(7385.0f) == "2:03:05");
}

TEST_CASE("ActiveEffects: a magnitude has the decimals it needs")
{
    CHECK(magnitudeText(25.0f) == "25");
    CHECK(magnitudeText(0.25f) == "0.25");
    CHECK(magnitudeText(-1.499999f) == "-1.5");
    CHECK(magnitudeText(100000.0f) == "100000");
}

TEST_CASE("ActiveEffects: found by the effect's name, its source's, or either's form ID")
{
    const std::vector<ActiveEffect> all{ { .number = 1, .formId = 0x1234, .name = "Fortify Strength", .sourceId = 0x58AAC, .sourceName = "Buffout" },
        { .number = 2, .formId = 0x5678, .name = "Slow Time", .sourceId = 0x58AA6, .sourceName = "Jet" } };
    using Places = std::vector<std::size_t>;
    CHECK(findEffects(all, search::SearchQuery("")) == Places{ 0, 1 });
    CHECK(findEffects(all, search::SearchQuery("stre")) == Places{ 0 });
    CHECK(findEffects(all, search::SearchQuery("jet")) == Places{ 1 });
    CHECK(findEffects(all, search::SearchQuery("00058AAC")) == Places{ 0 });
    CHECK(findEffects(all, search::SearchQuery("psycho")).empty());
}

TEST_CASE("ActiveEffects: two reads are of the same effects whatever their time")
{
    const std::vector<ActiveEffect> before{ { .number = 1, .formId = 1, .secondsLeft = 9.0f }, { .number = 2, .formId = 1 } };
    auto after = before;
    after[0].secondsLeft = 8.0f;
    CHECK(sameEffects(before, after));
    after[1].inactive = true;
    CHECK_FALSE(sameEffects(before, after));
    after = before;
    after.pop_back();
    CHECK_FALSE(sameEffects(before, after));
}

TEST_CASE("ActiveEffects: two effects of one ability that the game holds off have keys of their own")
{
    const ActiveEffect one{ .formId = 0x249F69, .sourceId = 0x249F6A, .place = 0 };
    auto other = one;
    other.place = 1;
    CHECK(effectKey(one) == "0-00249F6A-0");
    CHECK(effectKey(one) != effectKey(other));
}

TEST_CASE("ActiveEffects: the game's spell types by kind")
{
    CHECK(spellKindOf(4) == SpellKind::Ability);
    CHECK(spellKindOf(0) == SpellKind::Spell);
    CHECK(spellKindOf(10) == SpellKind::Addiction);
    CHECK(spellKindOf(1) == SpellKind::Disease);
    CHECK(spellKindOf(5) == SpellKind::Other);
}
