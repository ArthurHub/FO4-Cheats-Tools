#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <chrono>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include "actions/ActionRegistry.h"

using namespace cheats_tools::actions;

namespace
{
    /**
     * An action that takes an amount (whole number, default 1), a scale (number, required) and gives both back.
     */
    Action amountAction(std::string id = "test.amount")
    {
        return { .id = std::move(id),
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "amount", .type = ParamType::Int, .defaultValue = Value(1) }, { .name = "scale", .type = ParamType::Float } },
            .run = [](const Params& params) {
                auto result = ActionResult::done("Added.");
                result.data = { { "amount", params.getInt("amount") }, { "scale", params.getFloat("scale") } };
                return result;
            } };
    }
}

TEST_CASE("ActionRegistry: runs an action with its parameters, the defaults filled in")
{
    ActionRegistry registry;
    registry.add(amountAction());

    const auto result = registry.run("test.amount", { { "scale", 2.5f } });

    REQUIRE(result.isDone());
    CHECK(result.message == "Added.");
    REQUIRE(result.data.size() == 2);
    CHECK(std::get<int>(result.data[0].second) == 1);
    CHECK_THAT(std::get<float>(result.data[1].second), Catch::Matchers::WithinAbs(2.5f, 0.0001f));
}

TEST_CASE("ActionRegistry: a whole number is taken for a float parameter")
{
    ActionRegistry registry;
    registry.add(amountAction());

    const auto result = registry.run("test.amount", { { "scale", 3 } });

    REQUIRE(result.isDone());
    CHECK_THAT(std::get<float>(result.data[1].second), Catch::Matchers::WithinAbs(3.0f, 0.0001f));
}

TEST_CASE("ActionRegistry: refuses an unknown action or a bad parameter before the handler")
{
    ActionRegistry registry;
    int runs = 0;
    auto action = amountAction();
    action.run = [&runs](const Params&) {
        ++runs;
        return ActionResult::done("");
    };
    registry.add(std::move(action));

    CHECK(registry.run("test.none").status == ResultStatus::Refused);
    CHECK(registry.run("test.amount").status == ResultStatus::Refused);
    CHECK(registry.run("test.amount", { { "scale", 1.0f }, { "amont", 2 } }).status == ResultStatus::Refused);
    CHECK(registry.run("test.amount", { { "scale", 1.0f }, { "amount", 2.0f } }).status == ResultStatus::Refused);
    CHECK(registry.run("test.amount", { { "scale", std::string("big") } }).status == ResultStatus::Refused);
    CHECK(runs == 0);
}

TEST_CASE("ActionRegistry: a handler that throws has failed, and the listeners hear of it")
{
    ActionRegistry registry;
    auto action = amountAction();
    action.run = [](const Params&) -> ActionResult {
        throw std::runtime_error("no player");
    };
    registry.add(std::move(action));
    ResultStatus heard = ResultStatus::Done;
    registry.addRunListener([&heard](const Action&, const Params&, const ActionResult& result) {
        heard = result.status;
    });

    const auto result = registry.run("test.amount", { { "scale", 1.0f } });

    CHECK(result.status == ResultStatus::Failed);
    CHECK(result.message == "Failed: no player");
    CHECK(heard == ResultStatus::Failed);
}

TEST_CASE("ActionRegistry: listeners hear each run that reaches a handler, with its parameters")
{
    ActionRegistry registry;
    registry.add(amountAction());
    std::vector<std::string> heard;
    registry.addRunListener([&heard](const Action& action, const Params& params, const ActionResult&) {
        heard.push_back(std::format("{} {}", action.id, params.getInt("amount")));
    });

    registry.run("test.amount", { { "scale", 1.0f }, { "amount", 5 } });
    registry.run("test.amount");

    CHECK(heard == std::vector<std::string>{ "test.amount 5" });
}

TEST_CASE("ActionRegistry: lists the actions in the order registered")
{
    ActionRegistry registry;
    registry.add(amountAction("b.second"));
    registry.add(amountAction("a.first"));

    const auto actions = registry.actions();

    REQUIRE(actions.size() == 2);
    CHECK(actions[0]->id == "b.second");
    CHECK(actions[1]->id == "a.first");
    CHECK(registry.find("a.first") == actions[1]);
    CHECK(registry.find("c.none") == nullptr);
}

TEST_CASE("ActionRegistry: a bad definition throws")
{
    ActionRegistry registry;
    registry.add(amountAction());

    CHECK_THROWS_AS(registry.add(amountAction()), std::invalid_argument);
    CHECK_THROWS_AS(registry.add(Action{ .id = "",
                        .run =
                            [](const Params&) {
                                return ActionResult::done("");
                            } }),
        std::invalid_argument);
    CHECK_THROWS_AS(registry.add(Action{ .id = "test.noHandler" }), std::invalid_argument);
    CHECK_THROWS_AS(registry.add(Action{ .id = "test.temporary",
                        .actionClass = ActionClass::Temporary,
                        .run =
                            [](const Params&) {
                                return ActionResult::done("");
                            } }),
        std::invalid_argument);

    auto twice = amountAction("test.twice");
    twice.params.push_back({ .name = "amount", .type = ParamType::Int });
    CHECK_THROWS_AS(registry.add(std::move(twice)), std::invalid_argument);

    auto badDefault = amountAction("test.badDefault");
    badDefault.params[0].defaultValue = Value(1.0f);
    CHECK_THROWS_AS(registry.add(std::move(badDefault)), std::invalid_argument);
}

namespace
{
    /**
     * A save action as the mod's: pending until the game says a save of its name is done.
     */
    Action saveAction()
    {
        return { .id = "test.save",
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "name", .type = ParamType::String, .defaultValue = Value(std::string("Quick")) } },
            .run =
                [](const Params& params) {
                    const auto name = params.getString("name");
                    return ActionResult::pending("Saving as " + name + ".", name, [name] {
                        return ActionResult::done("Saved as " + name + ".");
                    });
                },
            .pends = true };
    }

    /**
     * A destructive action that counts its runs.
     */
    Action removeAction(int& runs)
    {
        return { .id = "test.removeAll", .actionClass = ActionClass::Destructive, .run = [&runs](const Params&) {
                    ++runs;
                    return ActionResult::done("Removed.");
                } };
    }

    /**
     * A registry with the save action, the destructive action and a clock the test moves.
     */
    struct SavingRegistry
    {
        ActionRegistry registry;
        int removes = 0;
        std::chrono::steady_clock::time_point now{};

        SavingRegistry()
        {
            registry.add(saveAction());
            registry.add(removeAction(removes));
            registry.setClock([this] {
                return now;
            });
        }
    };
}

TEST_CASE("ActionRegistry: a destructive action gets confirm, and runs only with it")
{
    SavingRegistry s;

    const auto params = s.registry.find("test.removeAll")->params;
    REQUIRE(params.size() == 1);
    CHECK(params[0].name == CONFIRM_PARAM);

    CHECK(s.registry.run("test.removeAll").status == ResultStatus::Refused);
    CHECK(s.removes == 0);
    CHECK(s.registry.run("test.removeAll", { { "confirm", true } }).isDone());
    CHECK(s.removes == 1);
}

TEST_CASE("ActionRegistry: a save is pending until the game says it is done")
{
    SavingRegistry s;
    std::vector<std::string> heard;
    s.registry.addRunListener([&heard](const Action& action, const Params&, const ActionResult& result) {
        heard.push_back(action.id + " " + result.message);
    });

    const auto result = s.registry.run("test.save", { { "name", std::string("Mine") } });

    CHECK(result.status == ResultStatus::Pending);
    REQUIRE(s.registry.pending());
    CHECK(s.registry.pending()->actionId == "test.save");
    CHECK(s.registry.pending()->save == "Mine");
    CHECK(s.registry.onGameSaved("Autosave").empty());

    const auto finished = s.registry.onGameSaved("Mine");

    REQUIRE(finished.size() == 1);
    CHECK(finished[0].actionId == "test.save");
    CHECK(finished[0].result.message == "Saved as Mine.");
    CHECK_FALSE(s.registry.pending());
    CHECK(heard == std::vector<std::string>{ "test.save Saving as Mine.", "test.save Saved as Mine." });
}

TEST_CASE("ActionRegistry: one run waits for a save at a time")
{
    SavingRegistry s;
    s.registry.run("test.save");

    CHECK(s.registry.run("test.save").status == ResultStatus::Refused);
    // an action that does not pend waits for nothing
    CHECK(s.registry.run("test.removeAll", { { "confirm", true } }).isDone());
}

TEST_CASE("ActionRegistry: a save not done in time fails")
{
    SavingRegistry s;
    s.registry.run("test.save", { { "name", std::string("Mine") } });

    s.now += SAVE_TIMEOUT - std::chrono::seconds(1);
    CHECK(s.registry.update().empty());
    s.now += std::chrono::seconds(1);
    const auto finished = s.registry.update();

    REQUIRE(finished.size() == 1);
    CHECK(finished[0].actionId == "test.save");
    CHECK(finished[0].result.message == "Failed: the save Mine was not done within 20 s.");
    CHECK_FALSE(s.registry.pending());
    CHECK(s.registry.onGameSaved("Mine").empty());
}

TEST_CASE("ActionRegistry: a game loaded drops the run waiting for a save")
{
    SavingRegistry s;
    s.registry.run("test.save", { { "name", std::string("Mine") } });

    const auto finished = s.registry.dropPending();

    REQUIRE(finished.size() == 1);
    CHECK(finished[0].result.message == "Failed: a game was loaded before the save Mine was done.");
    CHECK_FALSE(s.registry.pending());
    CHECK(s.registry.dropPending().empty());
}

TEST_CASE("ActionRegistry: a pending result from an action that does not pend, or with nothing to wait for, has failed")
{
    ActionRegistry registry;
    registry.add({ .id = "test.notPending", .actionClass = ActionClass::Persistent, .run = [](const Params&) {
                      return ActionResult::pending("Waiting.", "Some save", [] {
                          return ActionResult::done("");
                      });
                  } });
    registry.add({ .id = "test.nothing",
        .actionClass = ActionClass::Persistent,
        .run =
            [](const Params&) {
                return ActionResult{ .status = ResultStatus::Pending, .message = "Waiting." };
            },
        .pends = true });

    CHECK(registry.run("test.notPending").status == ResultStatus::Failed);
    CHECK(registry.run("test.nothing").message == "Failed: test.nothing answered pending with nothing to wait for.");
    CHECK_FALSE(registry.pending());
}

namespace
{
    /**
     * A registry with an action that waits for the game, as an attach the game makes on a later frame: done once the
     * test says the game did it, with a clock the test moves; and a save action.
     */
    struct PollingRegistry
    {
        ActionRegistry registry;
        std::optional<ActionResult> answer;
        bool timedOutGiven = true;
        std::chrono::steady_clock::time_point now{};
        std::vector<std::string> heard;

        PollingRegistry()
        {
            registry.add({ .id = "test.attach",
                .actionClass = ActionClass::Persistent,
                .run =
                    [this](const Params&) {
                        return ActionResult::pendingUntil(
                            "Attaching.",
                            [this] {
                                return answer;
                            },
                            std::chrono::milliseconds(5000),
                            timedOutGiven ? std::function([] {
                                return ActionResult::failed("Not attached.");
                            })
                                          : std::function<ActionResult()>());
                    },
                .pends = true });
            registry.add(saveAction());
            registry.setClock([this] {
                return now;
            });
            registry.addRunListener([this](const Action& action, const Params&, const ActionResult& result) {
                heard.push_back(action.id + " " + result.message);
            });
        }
    };
}

TEST_CASE("ActionRegistry: a run waiting for the game ends on the frame its poll answers")
{
    PollingRegistry p;

    const auto result = p.registry.run("test.attach");

    CHECK(result.status == ResultStatus::Pending);
    REQUIRE(p.registry.pending());
    CHECK(p.registry.pending()->actionId == "test.attach");
    CHECK(p.registry.pending()->save.empty());
    CHECK(p.registry.update().empty());
    CHECK(p.registry.onGameSaved("").empty());

    p.answer = ActionResult::done("Attached.");
    const auto finished = p.registry.update();

    REQUIRE(finished.size() == 1);
    CHECK(finished[0].actionId == "test.attach");
    CHECK(finished[0].result.message == "Attached.");
    CHECK_FALSE(p.registry.pending());
    CHECK(p.heard == std::vector<std::string>{ "test.attach Attaching.", "test.attach Attached." });
}

TEST_CASE("ActionRegistry: a run waiting for the game fails after its timeout, with its own result or a generic one")
{
    PollingRegistry p;
    p.registry.run("test.attach");

    p.now += std::chrono::milliseconds(4999);
    CHECK(p.registry.update().empty());
    p.now += std::chrono::milliseconds(1);
    const auto finished = p.registry.update();

    REQUIRE(finished.size() == 1);
    CHECK(finished[0].result.message == "Not attached.");
    CHECK_FALSE(p.registry.pending());

    p.timedOutGiven = false;
    p.registry.run("test.attach");
    p.now += std::chrono::seconds(5);
    const auto generic = p.registry.update();

    REQUIRE(generic.size() == 1);
    CHECK(generic[0].result.status == ResultStatus::Failed);
    CHECK(generic[0].result.message == "Failed: test.attach was not done within 5 s.");
}

TEST_CASE("ActionRegistry: one run waits at a time, for the game or a save")
{
    PollingRegistry p;
    p.registry.run("test.attach");

    CHECK(p.registry.run("test.attach").message == "Not run: waiting for test.attach to be done.");
    CHECK(p.registry.run("test.save").status == ResultStatus::Refused);

    p.answer = ActionResult::done("Attached.");
    p.registry.update();
    p.registry.run("test.save", { { "name", std::string("Mine") } });

    CHECK(p.registry.run("test.attach").message == "Not run: waiting for the save Mine.");
}

TEST_CASE("ActionRegistry: a game loaded fails the run waiting for the game")
{
    PollingRegistry p;
    p.registry.run("test.attach");

    const auto finished = p.registry.dropPending();

    REQUIRE(finished.size() == 1);
    CHECK(finished[0].result.message == "Failed: a game was loaded before test.attach was done.");
    CHECK_FALSE(p.registry.pending());
    CHECK(p.registry.update().empty());
}

TEST_CASE("ActionRegistry: a poll that throws or answers Pending again has failed")
{
    PollingRegistry p;
    p.registry.add({ .id = "test.throwing",
        .actionClass = ActionClass::Persistent,
        .run =
            [](const Params&) {
                return ActionResult::pendingUntil(
                    "Waiting.",
                    []() -> std::optional<ActionResult> {
                        throw std::runtime_error("no player");
                    },
                    std::chrono::seconds(1));
            },
        .pends = true });
    p.registry.run("test.throwing");

    const auto thrown = p.registry.update();

    REQUIRE(thrown.size() == 1);
    CHECK(thrown[0].result.message == "Failed: no player");

    p.registry.run("test.attach");
    p.answer = ActionResult::pendingUntil("Again.", {}, std::chrono::seconds(1));
    const auto again = p.registry.update();

    REQUIRE(again.size() == 1);
    CHECK(again[0].result.message == "Failed: test.attach answered pending again.");
}

TEST_CASE("ActionRegistry: a favorite keeps any action but a value, a destructive one and one that is no favorite")
{
    CHECK(canFavorite(amountAction()));
    CHECK(canFavorite({ .id = "test.switch", .actionClass = ActionClass::Temporary }));
    CHECK_FALSE(canFavorite({ .id = "test.value", .actionClass = ActionClass::Persistent, .readValue = [] {
                                 return std::optional<ValueSpec>();
                             } }));
    CHECK_FALSE(canFavorite({ .id = "test.removeAll", .actionClass = ActionClass::Destructive }));
    CHECK_FALSE(canFavorite({ .id = "test.remove", .actionClass = ActionClass::Persistent, .favorite = false }));
}

TEST_CASE("ActionRegistry: parameters for a run have their defaults filled in, or say why not")
{
    ActionRegistry registry;
    registry.add(amountAction());

    const auto filled = registry.paramsFor("test.amount", { { "scale", 2 } });
    REQUIRE(std::holds_alternative<Params>(filled));
    CHECK(std::get<Params>(filled).getInt("amount") == 1);
    CHECK_THAT(std::get<Params>(filled).getFloat("scale"), Catch::Matchers::WithinAbs(2.0, 0.0001));

    CHECK(std::get<std::string>(registry.paramsFor("test.amount", {})) == "test.amount needs scale.");
    CHECK(std::get<std::string>(registry.paramsFor("test.none", {})) == "There is no action test.none in this version of the mod.");
}

TEST_CASE("ActionRegistry: why a run cannot run now: no action, bad parameters, a form not in the game, the action's own check")
{
    ActionRegistry registry;
    registry.add(amountAction());
    bool bookmarkThere = true;
    registry.add({ .id = "test.go",
        .actionClass = ActionClass::Persistent,
        .params = { { .name = "place", .type = ParamType::Form, .defaultValue = Value(FormRef{ .plugin = "Fallout4.esm", .localId = 0x3C }) },
            { .name = "name", .type = ParamType::String } },
        .run =
            [](const Params&) {
                return ActionResult::done("Gone.");
            },
        .check =
            [&bookmarkThere](const Params& params) {
                return bookmarkThere ? std::string() : std::format("No bookmark {}.", params.getString("name"));
            } });
    registry.setFormCheck([](const FormRef& form) {
        return form.plugin == "DLCCoast.esm" ? std::string("DLCCoast.esm is not loaded.") : std::string();
    });

    CHECK(registry.whyNot("test.go", { { "name", std::string("Home") } }).empty());
    CHECK(registry.whyNot("test.go", { { "name", std::string("Home") }, { "place", FormRef{ .plugin = "DLCCoast.esm", .localId = 0x1 } } }) == "DLCCoast.esm is not loaded.");
    CHECK(registry.whyNot("test.go", {}) == "test.go needs name.");
    CHECK(registry.whyNot("test.gone", {}) == "There is no action test.gone in this version of the mod.");
    bookmarkThere = false;
    CHECK(registry.whyNot("test.go", { { "name", std::string("Home") } }) == "No bookmark Home.");
    CHECK(registry.whyNot("test.amount", { { "scale", 1.0f } }).empty());
}

TEST_CASE("ActionRegistry: a switch's favorite keeps no on, and is checked as turned on")
{
    ActionRegistry registry;
    bool on = false;
    registry.add({ .id = "test.switch",
        .actionClass = ActionClass::Temporary,
        .params = { { .name = "on", .type = ParamType::Bool } },
        .run =
            [](const Params&) {
                return ActionResult::done("Done.");
            },
        .isOn =
            [&on] {
                return on;
            },
        .turnOff =
            [] {
                return ActionResult::done("Off.");
            } });
    registry.add(amountAction());

    CHECK(std::get<ParamValues>(registry.favoriteParams("test.switch", { { "on", false } })).empty());
    CHECK(std::get<ParamValues>(registry.favoriteParams("test.switch", {})).empty());
    CHECK(registry.whyNot("test.switch", {}).empty());

    const auto amount = std::get<ParamValues>(registry.favoriteParams("test.amount", { { "scale", 2.0f } }));
    CHECK(std::get<int>(amount.at("amount")) == 1);
    CHECK(std::get<std::string>(registry.favoriteParams("test.amount", { { "on", true } })) == "test.amount has no parameter on.");
}

TEST_CASE("ActionRegistry: a favorite leaves out a target, which a run fills with its default, and an empty form names nothing missing")
{
    ActionRegistry registry;
    registry.add({ .id = "test.attach",
        .actionClass = ActionClass::Persistent,
        .params = { { .name = "mod", .type = ParamType::Form },
            { .name = "item", .type = ParamType::Form, .defaultValue = Value(FormRef{}), .target = true },
            { .name = "stack", .type = ParamType::Int, .defaultValue = Value(-1), .target = true } },
        .run = [](const Params& params) {
            return ActionResult::done(params.getForm("item").plugin.empty() ? "On the held weapon." : "On the item.");
        } });
    registry.setFormCheck([](const FormRef& form) {
        return form.plugin == "Fallout4.esm" ? std::string() : std::format("{} is not loaded.", form.plugin);
    });
    const FormRef barrel{ .plugin = "Fallout4.esm", .localId = 0xD2A93 };
    const FormRef rifle{ .plugin = "Fallout4.esm", .localId = 0xDF42E };

    const auto kept = std::get<ParamValues>(registry.favoriteParams("test.attach", { { "mod", barrel }, { "item", rifle }, { "stack", 1 } }));
    CHECK(kept.size() == 1);
    CHECK(std::get<FormRef>(kept.at("mod")) == barrel);
    CHECK(registry.whyNot("test.attach", kept).empty());
    CHECK(registry.run("test.attach", kept).message == "On the held weapon.");
    CHECK(registry.whyNot("test.attach", { { "mod", barrel }, { "item", FormRef{ .plugin = "DLCCoast.esm", .localId = 0x1 } } }) == "DLCCoast.esm is not loaded.");
}

TEST_CASE("ActionRegistry: a row asks why its action cannot run now only of a switch, and of an action it gives every parameter of")
{
    const auto refusing = [](const Params&) {
        return std::string("Not now.");
    };
    const auto run = [](const Params&) {
        return ActionResult::done("Done.");
    };
    bool on = false;
    const Action aSwitch{ .id = "test.switch",
        .actionClass = ActionClass::Temporary,
        .params = { { .name = "on", .type = ParamType::Bool }, { .name = "actor", .type = ParamType::Form, .defaultValue = Value(FormRef{}) } },
        .run = run,
        .check = refusing,
        .isOn = [&on] {
            return on;
        } };
    const Action amount{ .id = "test.amount",
        .actionClass = ActionClass::Destructive,
        .params = { { .name = "count", .type = ParamType::Int, .defaultValue = Value(1) }, { .name = "confirm", .type = ParamType::Bool, .defaultValue = Value(false) } },
        .run = run,
        .check = refusing };
    const Action picks{ .id = "test.go", .actionClass = ActionClass::Persistent, .params = { { .name = "name", .type = ParamType::String } }, .run = run, .check = refusing };
    const Action unchecked{ .id = "test.free", .actionClass = ActionClass::Persistent, .run = run };

    CHECK(whyNotAsRow(aSwitch) == "Not now.");
    CHECK(whyNotAsRow(amount) == "Not now.");
    // its check needs the name its row picks, so it is not asked with none
    CHECK(whyNotAsRow(picks).empty());
    CHECK(whyNotAsRow(unchecked).empty());
}

TEST_CASE("ActionRegistry: a run is refused with what the action's check says, before its handler, and a switch only as it is turned on")
{
    ActionRegistry registry;
    int runs = 0;
    bool on = true;
    const auto run = [&runs](const Params&) {
        ++runs;
        return ActionResult::done("Done.");
    };
    registry.add(
        { .id = "test.go", .actionClass = ActionClass::Persistent, .params = { { .name = "name", .type = ParamType::String } }, .run = run, .check = [](const Params& params) {
             return params.getString("name") == "gone" ? std::string("There is no gone.") : std::string();
         } });
    registry.add({ .id = "test.switch",
        .actionClass = ActionClass::Temporary,
        .params = { { .name = ON_PARAM, .type = ParamType::Bool } },
        .run = run,
        .check =
            [](const Params&) {
                return std::string("Not now.");
            },
        .isOn =
            [&on] {
                return on;
            },
        .turnOff =
            [] {
                return ActionResult::done("Off.");
            } });
    std::vector<ResultStatus> told;
    registry.addRunListener([&told](const Action&, const Params&, const ActionResult& result) {
        told.push_back(result.status);
    });

    const auto gone = registry.run("test.go", { { "name", std::string("gone") } });
    CHECK(gone.status == ResultStatus::Refused);
    CHECK(gone.message == "There is no gone.");
    CHECK(registry.run("test.switch", { { ON_PARAM, true } }).message == "Not now.");
    CHECK(runs == 0);
    CHECK(told == std::vector{ ResultStatus::Refused, ResultStatus::Refused });

    CHECK(registry.run("test.go", { { "name", std::string("here") } }).isDone());
    CHECK(registry.run("test.switch", { { ON_PARAM, false } }).isDone());
    CHECK(runs == 2);
}

TEST_CASE("ActionRegistry: the same parameters are the same names with the same values, a float within a part in ten thousand")
{
    const ParamValues place{ { "place", FormRef{ .plugin = "Fallout4.esm", .localId = 0x3C } }, { "x", 1000.0f }, { "heading", 90.0f } };

    CHECK(sameParams(place, ParamValues{ { "place", FormRef{ .plugin = "Fallout4.esm", .localId = 0x3C } }, { "x", 1000.04f }, { "heading", 90.0f } }));
    CHECK_FALSE(sameParams(place, ParamValues{ { "place", FormRef{ .plugin = "Fallout4.esm", .localId = 0x3C } }, { "x", 1001.0f }, { "heading", 90.0f } }));
    CHECK_FALSE(sameParams(place, ParamValues{ { "place", FormRef{ .plugin = "DLCCoast.esm", .localId = 0x3C } }, { "x", 1000.0f }, { "heading", 90.0f } }));
    CHECK_FALSE(sameParams(place, ParamValues{ { "place", FormRef{ .plugin = "Fallout4.esm", .localId = 0x3C } }, { "x", 1000.0f } }));
    CHECK_FALSE(sameParams(ParamValues{ { "count", 1 } }, ParamValues{ { "count", 1.0f } }));
    CHECK(sameParams({}, {}));
}
