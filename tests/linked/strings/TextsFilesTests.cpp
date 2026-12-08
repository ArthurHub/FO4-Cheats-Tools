#include <catch2/catch_test_macros.hpp>

#include "TextsChecks.h"

// The translations beside the mod's English (data/strings/CheatsToolsFO4_en.txt) against the English and the
// framework's: the framework's check (F4CF::test_texts).

TEST_CASE("TextsFiles: each translation beside the English has its keys and the framework's, keeping their values and tags")
{
    for (const auto& problem : f4cf::test::translationProblems(CHEATS_TOOLS_STRINGS_EN)) {
        FAIL_CHECK(problem);
    }
}
