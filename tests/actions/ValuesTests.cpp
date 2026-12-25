#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <limits>
#include <optional>
#include <string>

#include "actions/ActionRegistry.h"
#include "actions/Values.h"

using namespace cheats_tools::actions;
using Catch::Matchers::WithinAbs;

namespace
{
    constexpr auto ID = "test.value";
    constexpr float TOLERANCE = 0.0001f;

    /**
     * A value of the game's, from 1 to `most`, that can't be set for `whyNot` and is not there with no game.
     */
    struct Setup
    {
        float value = 5.0f;
        float most = 10.0f;
        bool game = true;
        std::string whyNot;
        std::string detail;
        ActionRegistry registry;

        ValueParts parts(const ParamType type)
        {
            return { .id = ID,
                .type = type,
                .set =
                    [this](const float set) {
                        value = set;
                        return ActionResult::done("Set.");
                    },
                .read =
                    [this] {
                        return game ? std::optional(ValueSpec{ .value = value, .detail = detail }) : std::nullopt;
                    },
                .whyNotSet =
                    [this] {
                        return whyNot;
                    },
                .range =
                    [this] {
                        return ValueRange{ .least = 1.0f, .most = most };
                    },
                .outOfRange =
                    [](const ValueRange& range) {
                        return ActionResult::refused("Up to " + std::to_string(static_cast<int>(range.most)) + ".");
                    } };
        }
    };
}

TEST_CASE("Values: a value is set by its parameter, whole or not, and read for its row")
{
    Setup setup;
    setup.registry.add(valueAction(setup.parts(ParamType::Int)));
    const auto& action = *setup.registry.find(ID);

    CHECK(action.actionClass == ActionClass::Persistent);
    CHECK_FALSE(canFavorite(action));
    CHECK_FALSE(canBeRecent(action));
    CHECK(setup.registry.run(ID, { { "value", 7 } }).isDone());
    CHECK_THAT(setup.value, WithinAbs(7.0f, TOLERANCE));
    REQUIRE(action.readValue());
    CHECK_THAT(action.readValue()->value, WithinAbs(7.0f, TOLERANCE));
    CHECK(action.readValue()->enabled);

    Setup withFraction;
    withFraction.registry.add(valueAction(withFraction.parts(ParamType::Float)));
    CHECK(withFraction.registry.run(ID, { { "value", 2.5f } }).isDone());
    CHECK_THAT(withFraction.value, WithinAbs(2.5f, TOLERANCE));
}

TEST_CASE("Values: one out of the range of the moment is refused, and one with no range takes all")
{
    Setup setup;
    setup.registry.add(valueAction(setup.parts(ParamType::Float)));

    CHECK(setup.registry.run(ID, { { "value", 11.0f } }).message == "Up to 10.");
    CHECK(setup.registry.run(ID, { { "value", 0.5f } }).status == ResultStatus::Refused);
    CHECK(setup.registry.run(ID, { { "value", std::numeric_limits<float>::quiet_NaN() } }).status == ResultStatus::Refused);
    CHECK_THAT(setup.value, WithinAbs(5.0f, TOLERANCE));
    CHECK(setup.registry.run(ID, { { "value", 10.0f } }).isDone());

    setup.most = 20.0f;
    CHECK(setup.registry.run(ID, { { "value", 11.0f } }).isDone());

    Setup toggle;
    auto parts = toggle.parts(ParamType::Int);
    parts.range = {};
    parts.outOfRange = {};
    toggle.registry.add(valueAction(std::move(parts)));
    CHECK(toggle.registry.run(ID, { { "value", 99 } }).isDone());
}

TEST_CASE("Values: one that can't be set now refuses its run, and its row is off and says why")
{
    Setup setup;
    setup.registry.add(valueAction(setup.parts(ParamType::Int)));
    const auto& action = *setup.registry.find(ID);
    setup.whyNot = "Not in Survival.";

    const auto refused = setup.registry.run(ID, { { "value", 7 } });
    CHECK(refused.status == ResultStatus::Refused);
    CHECK(refused.message == "Not in Survival.");
    CHECK_THAT(setup.value, WithinAbs(5.0f, TOLERANCE));
    auto spec = action.readValue();
    REQUIRE(spec);
    CHECK_FALSE(spec->enabled);
    CHECK(spec->detail == "Not in Survival.");
    CHECK_THAT(spec->value, WithinAbs(5.0f, TOLERANCE));

    // a detail of its own stays
    setup.detail = "Its menu sets it.";
    CHECK(action.readValue()->detail == "Its menu sets it.");
    CHECK_FALSE(action.readValue()->enabled);

    // with nothing to read there is no row's value
    setup.game = false;
    CHECK_FALSE(action.readValue());
}
