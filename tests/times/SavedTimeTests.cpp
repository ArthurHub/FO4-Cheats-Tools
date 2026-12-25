#include <catch2/catch_test_macros.hpp>

#include "times/SavedTime.h"

using namespace cheats_tools::times;

TEST_CASE("SavedTime: a time is written and read back, with or without its seconds")
{
    const SavedTime time{ .year = 2026, .month = 11, .day = 28, .hour = 9, .minute = 41, .second = 5 };
    CHECK(savedText(time) == "2026-11-28T09:41:05");
    CHECK(clockText(time) == "09:41");

    const auto read = parseSaved("2026-11-28T09:41:05");
    REQUIRE(read);
    CHECK(read->year == 2026);
    CHECK(read->month == 11);
    CHECK(read->day == 28);
    CHECK(read->hour == 9);
    CHECK(read->minute == 41);
    CHECK(read->second == 5);

    const auto noSeconds = parseSaved("2026-01-02 03:04");
    REQUIRE(noSeconds);
    CHECK(noSeconds->second == 0);

    CHECK_FALSE(parseSaved(""));
    CHECK_FALSE(parseSaved("yesterday"));
    CHECK_FALSE(parseSaved("2026-13-01T00:00:00"));
    CHECK_FALSE(parseSaved("2026-11-28T24:00:00"));
}
