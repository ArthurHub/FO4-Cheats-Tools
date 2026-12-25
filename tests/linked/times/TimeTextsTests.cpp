#include <catch2/catch_test_macros.hpp>

#include "../strings/TestTexts.h"
#include "times/TimeTexts.h"

using namespace cheats_tools::times;

TEST_CASE("TimeTexts: a date has its year only where it is not this one, and its short form never")
{
    test_texts::loadEnglish();
    const SavedTime saved{ .year = 2026, .month = 12, .day = 6, .hour = 9, .minute = 41 };

    CHECK(dateText(saved, { .year = 2026, .month = 12, .day = 25 }) == "6 December");
    CHECK(dateText(saved, { .year = 2027, .month = 1, .day = 1 }) == "6 December 2026");
    CHECK(shortDateText(saved) == "6 Dec");
}
