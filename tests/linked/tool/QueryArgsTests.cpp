#include <catch2/catch_test_macros.hpp>

#include <array>
#include <stdexcept>
#include <string>
#include <vector>

#include "tool/QueryArgs.h"

using namespace cheats_tools::tool;
using json = nlohmann::json;

TEST_CASE("QueryArgs: a text, a switch and a limit, their defaults where not given")
{
    const json args{ { "query", "raider" }, { "keywords", true }, { "limit", 20 } };

    CHECK(textArg(args, "query", "") == "raider");
    CHECK(textArg(args, "source", "all") == "all");
    CHECK(flagArg(args, "keywords"));
    CHECK_FALSE(flagArg(args, "slots"));
    CHECK(limitArg(args, 500) == 20);
    CHECK(limitArg(json::object(), 500) == DEFAULT_LIMIT);
    // a limit over the most is the most
    CHECK(limitArg({ { "limit", 5000 } }, 500) == 500);
}

TEST_CASE("QueryArgs: an argument of another type, or a limit under 1, throws")
{
    CHECK_THROWS_AS(textArg({ { "query", 5 } }, "query", ""), std::invalid_argument);
    CHECK_THROWS_AS(flagArg({ { "keywords", "yes" } }, "keywords"), std::invalid_argument);
    CHECK_THROWS_AS(limitArg({ { "limit", 0 } }, 500), std::invalid_argument);
    CHECK_THROWS_AS(limitArg({ { "limit", "10" } }, 500), std::invalid_argument);
}

TEST_CASE("QueryArgs: a number of 0 or more, none where it is not given, and another throws")
{
    CHECK(static_cast<int>(numberArg({ { "within", 12 } }, "within").value()) == 12);
    CHECK_FALSE(numberArg(json::object(), "within"));
    CHECK_THROWS_AS(numberArg({ { "within", -1 } }, "within"), std::invalid_argument);
    CHECK_THROWS_AS(numberArg({ { "within", "12" } }, "within"), std::invalid_argument);
}

TEST_CASE("QueryArgs: a form ID is hex, with or without 0x, and another text throws")
{
    CHECK(formIdArg({ { "form", "0001F66B" } }, "form") == 0x1F66Bu);
    CHECK(formIdArg({ { "form", "0xFE000800" } }, "form") == 0xFE000800u);
    CHECK_FALSE(formIdArg(json::object(), "form"));
    CHECK_FALSE(formIdArg({ { "form", "" } }, "form"));
    CHECK_THROWS_AS(formIdArg({ { "form", "Stimpak" } }, "form"), std::invalid_argument);
    CHECK_THROWS_AS(formIdArg({ { "form", "1F66B zz" } }, "form"), std::invalid_argument);
    CHECK_THROWS_AS(formIdArg({ { "form", "1FFFFFFFF" } }, "form"), std::invalid_argument);
}

TEST_CASE("QueryArgs: a choice and a plugin are their places, and one the list lacks throws")
{
    static constexpr std::array IDS{ "furniture", "statics" };
    const std::vector<std::string> plugins{ "Fallout4.esm", "DLCCoast.esm" };

    CHECK(choiceArg({ { "type", "statics" } }, "type", IDS) == 1u);
    CHECK_FALSE(choiceArg(json::object(), "type", IDS));
    CHECK_THROWS_AS(choiceArg({ { "type", "static" } }, "type", IDS), std::invalid_argument);
    // a choice's id by a function of it
    CHECK(choiceArg({ { "type", "b" } }, "type", std::array{ 'a', 'b' }, [](const char id) {
        return std::string(1, id);
    }) == 1u);
    CHECK(pluginArg({ { "plugin", "DLCCoast.esm" } }, plugins) == 1u);
    CHECK_FALSE(pluginArg(json::object(), plugins));
    CHECK_THROWS_AS(pluginArg({ { "plugin", "Other.esp" } }, plugins), std::invalid_argument);
}

TEST_CASE("QueryArgs: a limited list counts everything found and holds the entries up to the limit")
{
    LimitedList list({ { "limit", 2 } }, 500);
    for (int value = 0; value < 5; ++value) {
        if (list.takes()) {
            list.add(value);
        }
    }

    CHECK(list.total() == 5);
    CHECK(std::move(list).entries() == json::array({ 0, 1 }));
    // nothing found is an empty list, not null
    CHECK(LimitedList(json::object(), 500).entries() == json::array());
}
