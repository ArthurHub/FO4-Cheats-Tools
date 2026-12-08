#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <vector>

#include "TextsChecks.h"

// The mod's English (data/strings/CheatsToolsFO4_en.txt) against the keys the code and the config spec show, and the
// translations beside it against the English and the framework's: the framework's checks (F4CF::test_texts).

TEST_CASE("TextsFiles: every key the code shows is in the English file, and every key of it is shown")
{
    auto files = f4cf::test::filesUnder(CHEATS_TOOLS_SOURCE_DIR, { ".cpp", ".h" });
    for (auto& spec : f4cf::test::filesUnder(CHEATS_TOOLS_SPEC_DIR, { "spec.json" })) {
        files.push_back(std::move(spec));
    }
    for (const auto& problem : f4cf::test::codeKeyProblems(CHEATS_TOOLS_STRINGS_EN, files)) {
        FAIL_CHECK(problem);
    }
}

TEST_CASE("TextsFiles: each translation beside the English has its keys and the framework's, keeping their values and tags")
{
    for (const auto& problem : f4cf::test::translationProblems(CHEATS_TOOLS_STRINGS_EN)) {
        FAIL_CHECK(problem);
    }
}
