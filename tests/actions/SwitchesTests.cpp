#include <catch2/catch_test_macros.hpp>

#include <string>
#include <variant>

#include "actions/ActionRegistry.h"
#include "actions/Switches.h"

using namespace cheats_tools::actions;

namespace
{
    /**
     * A switch whose state is `on`, that can't be turned on for `whyNot`.
     */
    Switch testSwitch(bool& on, const std::string& whyNot)
    {
        return { .id = "test.switch",
            .turn =
                [&on](const bool turnedOn) {
                    on = turnedOn;
                    return switchResult(turnedOn ? "It is on." : "It is off.", turnedOn);
                },
            .isOn =
                [&on] {
                    return on;
                },
            .whyNotOn =
                [&whyNot] {
                    return whyNot;
                } };
    }
}

TEST_CASE("Switches: a switch is turned on and off by its parameter, and off by Reset, each result telling which")
{
    bool on = false;
    const std::string whyNot;
    ActionRegistry registry;
    registry.add(switchAction(testSwitch(on, whyNot)));
    const auto action = registry.find("test.switch");
    REQUIRE(action);
    CHECK(isSwitch(*action));

    const auto turnedOn = registry.run("test.switch", { { ON_PARAM, true } });
    CHECK(turnedOn.message == "It is on.");
    CHECK(std::get<bool>(turnedOn.data.at(0).second));
    CHECK(action->isOn());

    CHECK(registry.run("test.switch", { { ON_PARAM, false } }).message == "It is off.");
    CHECK_FALSE(on);

    on = true;
    CHECK(action->turnOff().message == "It is off.");
    CHECK_FALSE(on);
}

TEST_CASE("Switches: one that can't be turned on now says why, to its row and its run, and is turned off all the same")
{
    bool on = false;
    const std::string whyNot = "No game is loaded.";
    ActionRegistry registry;
    registry.add(switchAction(testSwitch(on, whyNot)));

    CHECK(whyNotAsRow(*registry.find("test.switch")) == whyNot);
    const auto refused = registry.run("test.switch", { { ON_PARAM, true } });
    CHECK(refused.status == ResultStatus::Refused);
    CHECK(refused.message == whyNot);
    CHECK_FALSE(on);

    // on already, its row is pressed to turn it off
    on = true;
    CHECK(whyNotAsRow(*registry.find("test.switch")).empty());
    CHECK(registry.run("test.switch", { { ON_PARAM, false } }).isDone());
    CHECK_FALSE(on);
}

TEST_CASE("Switches: one that can always be turned on has no check")
{
    bool on = false;
    const std::string whyNot;
    auto made = testSwitch(on, whyNot);
    made.whyNotOn = nullptr;

    const auto action = switchAction(std::move(made));

    CHECK_FALSE(action.check);
    CHECK(whyNotAsRow(action).empty());
}
