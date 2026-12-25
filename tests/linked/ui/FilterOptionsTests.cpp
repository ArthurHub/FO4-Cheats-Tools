#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ui/FilterOptions.h"

using namespace cheats_tools;

namespace
{
    /**
     * An index of three plugins, two with rows.
     */
    struct Index
    {
        std::vector<std::string> names{ "Fallout4.esm", "Empty.esp", "Mod.esp" };
        std::vector<std::size_t> withRows{ 0, 2 };

        [[nodiscard]] const std::vector<std::string>& plugins() const
        {
            return names;
        }

        [[nodiscard]] const std::vector<std::size_t>& sources() const
        {
            return withRows;
        }
    };
}

TEST_CASE("FilterOptions: a choice has each option's name and count, the one chosen, the rule, and a pick gives the option's value")
{
    ui::FilterOptions<int> options;
    options.add(-1, "All", 9);
    options.addRule();
    options.add(10, "Ten", 4);
    options.add(20, "Twenty", 5);
    int picked = 0;

    const auto choice = options.choice("items.from", 20, "Help.", [&](const int value) {
        picked = value;
    });

    CHECK(choice.names == std::vector<std::string_view>{ "All", "Ten", "Twenty" });
    CHECK(choice.counts == std::vector<std::string_view>{ "9", "4", "5" });
    CHECK(choice.leads.empty());
    CHECK(choice.chosen == 2);
    CHECK(choice.ruleAfter == 0);
    CHECK(choice.help == "Help.");
    CHECK(options.nameOf(20) == "Twenty");
    CHECK(options.countOf(20) == 5);
    choice.pick(1);
    CHECK(picked == 10);
}

TEST_CASE("FilterOptions: a value that is no option counts as the first, and there is nothing with no options")
{
    ui::FilterOptions<int> options;
    CHECK(options.empty());
    CHECK(options.nameOf(1).empty());
    CHECK(options.countOf(1) == 0);

    options.add(0, "All", 3);
    options.add(1, "One", 3);

    CHECK(options.choice("items.from", 7, "", nullptr).chosen == 0);
    CHECK(options.nameOf(7) == "All");
}

TEST_CASE("FilterOptions: options with no count have none, and an empty lead is a lead")
{
    ui::FilterOptions<bool> places;
    places.add(false, "You");
    places.add(true, "Target");
    CHECK(places.choice("sounds.where", true, "", nullptr).counts.empty());
    CHECK_FALSE(places.choice("sounds.where", true, "", nullptr).ruleAfter);

    ui::FilterOptions<int> led;
    led.add(0, "All", 2, std::string());
    led.add(1, "Fallout4.esm", 2, "00");
    CHECK(led.choice("items.from", 0, "", nullptr).leads == std::vector<std::string_view>{ "", "00" });
}

TEST_CASE("FilterOptions: From has every plugin first, then those with rows, and the one chosen though it has none")
{
    const Index index;
    const auto count = [](const std::optional<std::size_t> plugin) {
        return !plugin ? std::size_t{ 3 } : *plugin == 0 ? std::size_t{ 3 } : std::size_t{ 0 };
    };

    const auto every = ui::pluginOptions("All plugins", index, std::nullopt, count);
    const auto everyChoice = every.choice("sounds.from", std::nullopt, "", nullptr);
    CHECK(everyChoice.names == std::vector<std::string_view>{ "All plugins", "Fallout4.esm" });
    CHECK(everyChoice.ruleAfter == 0);

    const auto chosen = ui::pluginOptions("All plugins", index, 2, count);
    const auto choice = chosen.choice("sounds.from", 2, "", nullptr);
    CHECK(choice.names == std::vector<std::string_view>{ "All plugins", "Fallout4.esm", "Mod.esp" });
    CHECK(choice.counts == std::vector<std::string_view>{ "3", "3", "0" });
    CHECK(choice.chosen == 2);
}
