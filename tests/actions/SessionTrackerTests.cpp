#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "actions/SessionTracker.h"

using namespace cheats_tools::actions;
using f4cf::game::HeldSettings;
using f4cf::game::HoldSteps;
using f4cf::game::SaveHolds;
using f4cf::game::SettingAccess;
using f4cf::game::SettingValue;

namespace
{
    /**
     * A switch as the game would hold it: run with `on` sets it, turnOff clears it.
     */
    struct Switch
    {
        bool on = false;

        Action action(std::string id)
        {
            return { .id = std::move(id),
                .actionClass = ActionClass::Temporary,
                .params = { { .name = "on", .type = ParamType::Bool } },
                .run =
                    [this](const Params& params) {
                        on = params.getBool("on");
                        return ActionResult::done(on ? "On." : "Off.");
                    },
                .isOn =
                    [this] {
                        return on;
                    },
                .turnOff =
                    [this] {
                        on = false;
                        return ActionResult::done("Off.");
                    } };
        }
    };

    /**
     * A temporary value as the game would hold it, game speed: run with `value` sets it, on while it is not 1, and
     * turnOff puts 1 back.
     */
    struct Speed
    {
        float value = 1.0f;

        Action action(std::string id)
        {
            return { .id = std::move(id),
                .actionClass = ActionClass::Temporary,
                .params = { { .name = "value", .type = ParamType::Float } },
                .run =
                    [this](const Params& params) {
                        value = params.getFloat("value");
                        return ActionResult::done("Set.");
                    },
                .favorite = false,
                .isOn =
                    [this] {
                        return value < 1.0f;
                    },
                .turnOff =
                    [this] {
                        value = 1.0f;
                        return ActionResult::done("Back.");
                    },
                .readValue =
                    [this] {
                        return std::optional(ValueSpec{ .value = value, .max = 1.0f });
                    } };
        }
    };

    std::vector<std::string> ids(const std::vector<const Action*>& actions)
    {
        std::vector<std::string> list;
        for (const auto action : actions) {
            list.push_back(action->id);
        }
        return list;
    }
}

TEST_CASE("SessionTracker: lists the temporary actions the mod turned on, in that order")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    Switch godMode, noClip;
    registry.add(godMode.action("player.godMode"));
    registry.add(noClip.action("player.noClip"));

    registry.run("player.noClip", { { "on", true } });
    registry.run("player.godMode", { { "on", true } });
    registry.run("player.noClip", { { "on", true } });

    CHECK(ids(tracker.onActions()) == std::vector<std::string>{ "player.noClip", "player.godMode" });

    registry.run("player.noClip", { { "on", false } });

    CHECK(ids(tracker.onActions()) == std::vector<std::string>{ "player.godMode" });
}

TEST_CASE("SessionTracker: only the mod's own runs, and only those done")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    Switch byConsole, refused;
    registry.add(byConsole.action("player.godMode"));
    auto action = refused.action("player.immortal");
    action.run = [&refused](const Params&) {
        refused.on = true;
        return ActionResult::refused("Not turned on.");
    };
    registry.add(std::move(action));

    byConsole.on = true;
    registry.run("player.immortal", { { "on", true } });

    CHECK(tracker.onActions().empty());
}

TEST_CASE("SessionTracker: one turned off by other means is no longer listed")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    Switch godMode;
    registry.add(godMode.action("player.godMode"));
    registry.run("player.godMode", { { "on", true } });

    godMode.on = false;

    CHECK(tracker.onActions().empty());
}

TEST_CASE("SessionTracker: Reset all turns each off, and keeps one that stays on")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    Switch godMode, stuck;
    registry.add(godMode.action("player.godMode"));
    auto action = stuck.action("player.stuck");
    action.turnOff = []() -> ActionResult {
        throw std::runtime_error("held by the game");
    };
    registry.add(std::move(action));
    registry.run("player.godMode", { { "on", true } });
    registry.run("player.stuck", { { "on", true } });

    const auto entries = tracker.resetAll();

    REQUIRE(entries.size() == 2);
    CHECK(entries[0].id == "player.godMode");
    CHECK(entries[0].result.isDone());
    CHECK(entries[1].result.status == ResultStatus::Failed);
    CHECK_FALSE(godMode.on);
    CHECK(ids(tracker.onActions()) == std::vector<std::string>{ "player.stuck" });
}

TEST_CASE("SessionTracker: turns off one action, and refuses one that is not on")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    Switch godMode, noClip;
    registry.add(godMode.action("player.godMode"));
    registry.add(noClip.action("player.noClip"));
    registry.run("player.godMode", { { "on", true } });
    registry.run("player.noClip", { { "on", true } });

    CHECK(tracker.turnOff("player.godMode").isDone());
    CHECK_FALSE(godMode.on);
    CHECK(ids(tracker.onActions()) == std::vector<std::string>{ "player.noClip" });
    CHECK(tracker.turnOff("player.godMode").status == ResultStatus::Refused);
    CHECK(tracker.turnOff("player.none").status == ResultStatus::Refused);
}

TEST_CASE("SessionTracker: the end of the session forgets what was on")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    Switch godMode;
    registry.add(godMode.action("player.godMode"));
    registry.run("player.godMode", { { "on", true } });

    tracker.clear();

    CHECK(tracker.onActions().empty());
    CHECK(tracker.resetAll().empty());
}

TEST_CASE("SessionTracker: a checkpoint the mod loaded keeps what was on to turn on again, and the recent runs, not the spawns")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    Switch godMode, noClip, freeze;
    registry.add(godMode.action("player.godMode"));
    registry.add(noClip.action("player.noClip"));
    registry.add(freeze.action("world.freezeTime"));
    registry.add({ .id = "items.add", .actionClass = ActionClass::Persistent, .run = [](const Params&) {
                      return ActionResult::done("Added.");
                  } });
    registry.run("player.noClip", { { "on", true } });
    registry.run("world.freezeTime", { { "on", true } });
    registry.run("player.godMode", { { "on", true } });
    registry.run("items.add", {});
    tracker.spawns().add({});
    // the console turned it off: it is not turned on again
    freeze.on = false;

    const auto kept = tracker.keepForOwnLoad();

    CHECK(kept == std::vector<std::string>{ "player.noClip", "player.godMode" });
    CHECK(tracker.onActions().empty());
    CHECK(tracker.spawns().spawns().empty());
    REQUIRE(tracker.recent().size() == 1);
    CHECK(tracker.recent()[0].action == "items.add");

    // the load turned them off in the game
    godMode.on = noClip.on = false;
    const auto entries = tracker.turnBackOn(kept);

    REQUIRE(entries.size() == 2);
    CHECK(entries[0].result.isDone());
    CHECK(godMode.on);
    CHECK(noClip.on);
    CHECK(ids(tracker.onActions()) == std::vector<std::string>{ "player.noClip", "player.godMode" });
    CHECK(tracker.recent()[0].action == "items.add");
}

TEST_CASE("SessionTracker: what a load turned off is offered, until it is turned on again")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    Switch godMode, noClip;
    Speed speed;
    registry.add(godMode.action("player.godMode"));
    registry.add(noClip.action("player.noClip"));
    registry.add(speed.action("world.gameSpeed"));
    CHECK(tracker.offered().empty());
    CHECK(tracker.turnOffered().empty());

    registry.run("player.noClip", { { "on", true } });
    registry.run("world.gameSpeed", { { "value", 0.5f } });
    registry.run("player.godMode", { { "on", true } });
    tracker.clearForLoad();
    godMode.on = noClip.on = false;

    const std::vector<std::string> both{ "player.noClip", "player.godMode" };
    CHECK(tracker.offered() == both);
    CHECK(tracker.onActions().empty());
    CHECK_FALSE(tracker.inUse());

    SECTION("a second load with nothing on keeps them")
    {
        tracker.clearForLoad();
        CHECK(tracker.offered() == both);
    }
    SECTION("a load with another on replaces them")
    {
        registry.run("player.godMode", { { "on", true } });
        CHECK(tracker.offered() == std::vector<std::string>{ "player.noClip" });
        tracker.clearForLoad();
        godMode.on = false;
        CHECK(tracker.offered() == std::vector<std::string>{ "player.godMode" });
    }
    SECTION("one on again by itself is offered no more, turned off after too")
    {
        registry.run("player.godMode", { { "on", true } });
        tracker.turnOff("player.godMode");
        CHECK(tracker.offered() == std::vector<std::string>{ "player.noClip" });
    }
    SECTION("turned on, they are listed and offered no more")
    {
        CHECK(tracker.turnOffered().size() == 2);
        CHECK(ids(tracker.onActions()) == both);
        tracker.resetAll();
        CHECK(tracker.offered().empty());
    }
    SECTION("a new game offers nothing")
    {
        tracker.clear();
        CHECK(tracker.offered().empty());
    }
}

TEST_CASE("SessionTracker: a switch comes back after a load with what it was last turned on with")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    Switch ammo;
    const FormRef dogmeat{ .plugin = "Fallout4.esm", .localId = 0x1D162 };
    const FormRef piper{ .plugin = "Fallout4.esm", .localId = 0x2F1F };
    std::vector<FormRef> heldOn;
    auto cheat = ammo.action("companion.infiniteAmmo");
    cheat.params.push_back({ .name = "actor", .type = ParamType::Form, .defaultValue = Value(FormRef{}), .target = true });
    cheat.run = [&heldOn, run = cheat.run](const Params& params) {
        if (params.getBool("on")) {
            heldOn.push_back(params.getForm("actor"));
        }
        return run(params);
    };
    registry.add(std::move(cheat));
    registry.run("companion.infiniteAmmo", { { "on", true }, { "actor", dogmeat } });
    registry.run("companion.infiniteAmmo", { { "on", true }, { "actor", piper } });

    SECTION("a checkpoint's")
    {
        const auto kept = tracker.keepForOwnLoad();
        ammo.on = false;
        tracker.turnBackOn(kept);
    }
    SECTION("any other save's, as it is offered")
    {
        tracker.clearForLoad();
        ammo.on = false;
        tracker.turnOffered();
    }
    CHECK(heldOn == std::vector<FormRef>{ dogmeat, piper, piper });
}

TEST_CASE("SessionTracker: what a load turned off that cannot come back is told, and offered while none came back")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    Switch godMode, companion;
    bool alone = false;
    registry.add(godMode.action("player.godMode"));
    auto cheat = companion.action("companion.infiniteAmmo");
    cheat.run = [&alone, run = cheat.run](const Params& params) {
        return alone ? ActionResult::refused("No companion.") : run(params);
    };
    registry.add(std::move(cheat));
    registry.run("companion.infiniteAmmo", { { "on", true } });

    SECTION("alone")
    {
        tracker.clearForLoad();
        companion.on = false;
        alone = true;
        const auto entries = tracker.turnOffered();
        REQUIRE(entries.size() == 1);
        CHECK(entries[0].result.message == "No companion.");
        CHECK(tracker.offered().size() == 1);
    }
    SECTION("with one that comes back")
    {
        registry.run("player.godMode", { { "on", true } });
        tracker.clearForLoad();
        companion.on = godMode.on = false;
        alone = true;
        CHECK(tracker.turnOffered().size() == 2);
        CHECK(godMode.on);
        CHECK(tracker.offered().empty());
    }
}

TEST_CASE("SessionTracker: a temporary value is on while changed, Reset puts it back, and a checkpoint's load does not keep it")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    Switch godMode;
    Speed speed;
    registry.add(godMode.action("player.godMode"));
    registry.add(speed.action("world.gameSpeed"));
    CHECK_FALSE(isSwitch(*registry.find("world.gameSpeed")));
    CHECK(isSwitch(*registry.find("player.godMode")));

    registry.run("world.gameSpeed", { { "value", 0.25f } });
    registry.run("player.godMode", { { "on", true } });
    CHECK(ids(tracker.onActions()) == std::vector<std::string>{ "world.gameSpeed", "player.godMode" });

    const auto kept = tracker.keepForOwnLoad();
    CHECK(kept == std::vector<std::string>{ "player.godMode" });

    registry.run("world.gameSpeed", { { "value", 0.5f } });
    CHECK(ids(tracker.onActions()) == std::vector<std::string>{ "world.gameSpeed" });
    const auto reset = tracker.resetAll();
    REQUIRE(reset.size() == 1);
    CHECK(reset[0].result.isDone());
    CHECK_FALSE(registry.find("world.gameSpeed")->isOn());
    CHECK(tracker.onActions().empty());
}

TEST_CASE("SessionTracker: the recent runs are the last three of persistent actions a favorite can keep, whatever their result")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    Switch godMode;
    registry.add(godMode.action("player.godMode"));
    bool refuse = false;
    registry.add({ .id = "items.add",
        .actionClass = ActionClass::Persistent,
        .params = { { .name = "count", .type = ParamType::Int, .defaultValue = Value(1) } },
        .run =
            [&refuse](const Params&) {
                return refuse ? ActionResult::refused("Not added.") : ActionResult::done("Added.");
            },
        .describe =
            [](const Params& params) {
                return "Stimpak ×" + std::to_string(params.getInt("count"));
            } });
    const auto done = [](const Params&) {
        return ActionResult::done("Done.");
    };
    registry.add({ .id = "player.health", .actionClass = ActionClass::Persistent, .params = { { .name = "value", .type = ParamType::Float } }, .run = done, .readValue = [] {
                      return std::optional<ValueSpec>();
                  } });
    registry.add({ .id = "items.removeAll", .actionClass = ActionClass::Destructive, .run = done });
    registry.add({ .id = "actors.removeSpawn", .actionClass = ActionClass::Persistent, .run = done, .favorite = false });
    registry.add({ .id = "session.save", .actionClass = ActionClass::Persistent, .run = done, .recent = false });
    registry.add({ .id = "developer.whereAmI", .run = done });

    CHECK(tracker.recent().empty());
    registry.run("items.add", { { "count", 25 } });
    REQUIRE(tracker.recent().size() == 1);
    CHECK(tracker.recent()[0].action == "items.add");
    CHECK(std::get<int>(tracker.recent()[0].params.at("count")) == 25);
    CHECK(tracker.recent()[0].name == "Stimpak ×25");
    CHECK(tracker.recent()[0].result.message == "Added.");
    const auto serial = tracker.recent()[0].serial;

    // a switch, a value, a destructive action, a Remove, a save and a read are not listed
    registry.run("player.godMode", { { "on", true } });
    registry.run("player.health", { { "value", 50.0f } });
    registry.run("items.removeAll", { { "confirm", true } });
    registry.run("actors.removeSpawn", {});
    registry.run("session.save", {});
    registry.run("developer.whereAmI", {});
    REQUIRE(tracker.recent().size() == 1);
    CHECK(tracker.recent()[0].serial == serial);

    // a refused run is kept too, to be tried again
    refuse = true;
    registry.run("items.add", { { "count", 5 } });
    CHECK(tracker.recent()[0].serial > serial);
    CHECK(tracker.recent()[0].result.status == ResultStatus::Refused);
    REQUIRE(tracker.recent().size() == 2);
    CHECK(tracker.recent()[1].serial == serial);

    // run again it moves to the head, in place of its earlier run
    refuse = false;
    registry.run("items.add", { { "count", 25 } });
    REQUIRE(tracker.recent().size() == 2);
    CHECK(tracker.recent()[0].name == "Stimpak ×25");
    CHECK(tracker.recent()[0].serial > serial);
    CHECK(tracker.recent()[1].name == "Stimpak ×5");

    // a fourth drops the oldest
    registry.run("items.add", { { "count", 1 } });
    registry.run("items.add", { { "count", 2 } });
    REQUIRE(tracker.recent().size() == MAX_RECENT);
    CHECK(tracker.recent()[0].name == "Stimpak ×2");
    CHECK(tracker.recent()[2].name == "Stimpak ×25");

    tracker.clear();
    CHECK(tracker.recent().empty());
}

TEST_CASE("SessionTracker: a recent run leaves out its targets, so it acts on their default")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    registry.add({ .id = "items.attachMod",
        .actionClass = ActionClass::Persistent,
        .params = { { .name = "mod", .type = ParamType::Int }, { .name = "stack", .type = ParamType::Int, .defaultValue = Value(-1), .target = true } },
        .run = [](const Params&) {
            return ActionResult::done("Attached.");
        } });

    registry.run("items.attachMod", { { "mod", 7 }, { "stack", 2 } });

    REQUIRE(tracker.recent().size() == 1);
    CHECK(tracker.recent()[0].params.size() == 1);
    CHECK(std::get<int>(tracker.recent()[0].params.at("mod")) == 7);
}

TEST_CASE("SessionTracker: the mod is in use from the panel's open or the first run, until a load the mod did not start")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    registry.add({ .id = "developer.whereAmI", .actionClass = ActionClass::ReadOnly, .run = [](const Params&) {
                      return ActionResult::refused("No game.");
                  } });
    CHECK_FALSE(tracker.inUse());

    // a run that reached its handler, whatever its class and result
    registry.run("developer.whereAmI", {});
    CHECK(tracker.inUse());
    tracker.clear();
    CHECK_FALSE(tracker.inUse());

    // a run the registry refused before its handler is no use
    registry.run("developer.nothing", {});
    CHECK_FALSE(tracker.inUse());

    tracker.markUsed();
    CHECK(tracker.inUse());

    // a checkpoint the mod loaded keeps it in use
    tracker.keepForOwnLoad();
    CHECK(tracker.inUse());
    tracker.clear();
    CHECK_FALSE(tracker.inUse());
}

TEST_CASE("SessionTracker: the mod is in use while a run is pending")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    registry.add({ .id = "developer.save",
        .actionClass = ActionClass::Persistent,
        .run =
            [](const Params&) {
                return ActionResult::pending("Saving.", "Mine", [] {
                    return ActionResult::done("Saved.");
                });
            },
        .pends = true });

    registry.run("developer.save", {});
    tracker.clear();
    CHECK(tracker.inUse());

    registry.onGameSaved("Mine");
    REQUIRE_FALSE(registry.pending());
    tracker.clear();
    CHECK_FALSE(tracker.inUse());
}

namespace
{
    /**
     * A keyword a cheat holds on the player: whether it is in the game now.
     */
    struct HeldKeyword
    {
        bool inGame = false;

        HoldSteps steps()
        {
            return { .apply =
                         [this] {
                             inGame = true;
                             return true;
                         },
                .putBack =
                    [this] {
                        inGame = false;
                    } };
        }
    };

    /**
     * A cheat with a hold, as the game side registers it: its switch holds and releases, and is on while its hold is.
     */
    Action heldCheat(std::string id, SaveHolds& holds, HeldKeyword& keyword)
    {
        return { .id = id,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [id, &holds, &keyword](const Params& params) {
                    if (params.getBool("on")) {
                        holds.hold(id, keyword.steps());
                    } else {
                        holds.release(id);
                    }
                    return ActionResult::done("Switched.");
                },
            .isOn =
                [id, &holds] {
                    return holds.isOn(id);
                },
            .turnOff =
                [id, &holds] {
                    holds.release(id);
                    return ActionResult::done("Off.");
                } };
    }
}

TEST_CASE("SessionTracker: ends the holds as a save loads")
{
    ActionRegistry registry;
    SaveHolds holds;
    HeldSettings settings;
    SessionTracker tracker(registry, holds, settings);
    HeldKeyword keyword;
    registry.add(heldCheat("player.neverBreaks", holds, keyword));
    registry.run("player.neverBreaks", { { "on", true } });
    REQUIRE(keyword.inGame);

    tracker.clear();

    CHECK_FALSE(keyword.inGame);
    CHECK_FALSE(holds.isOn("player.neverBreaks"));
    CHECK(tracker.onActions().empty());
}

TEST_CASE("SessionTracker: a checkpoint the mod loads ends the holds, and what was on is held again")
{
    ActionRegistry registry;
    SaveHolds holds;
    HeldSettings settings;
    SessionTracker tracker(registry, holds, settings);
    HeldKeyword keyword;
    registry.add(heldCheat("player.neverBreaks", holds, keyword));
    registry.run("player.neverBreaks", { { "on", true } });

    const auto kept = tracker.keepForOwnLoad();

    CHECK(kept == std::vector<std::string>{ "player.neverBreaks" });
    CHECK_FALSE(keyword.inGame);
    CHECK_FALSE(holds.isOn("player.neverBreaks"));

    tracker.turnBackOn(kept);

    CHECK(keyword.inGame);
    CHECK(holds.isApplied("player.neverBreaks"));
}

TEST_CASE("SessionTracker: Reset releases a cheat's hold through its action")
{
    ActionRegistry registry;
    SaveHolds holds;
    HeldSettings settings;
    SessionTracker tracker(registry, holds, settings);
    HeldKeyword keyword;
    registry.add(heldCheat("player.neverBreaks", holds, keyword));
    registry.run("player.neverBreaks", { { "on", true } });

    tracker.resetAll();

    CHECK_FALSE(keyword.inGame);
    CHECK_FALSE(holds.isOn("player.neverBreaks"));
}

namespace
{
    /**
     * The game's settings as the held settings read and write them, by name.
     */
    struct FakeGame
    {
        std::map<std::string, SettingValue> settings{ { "fJumpHeightMin", 90.0f }, { "fAVDCarryWeightBase", 200.0f } };

        SettingAccess access()
        {
            return { .read = [this](const std::string& name) -> std::optional<SettingValue> {
                        const auto found = settings.find(name);
                        return found == settings.end() ? std::nullopt : std::optional(found->second);
                    },
                .write =
                    [this](const std::string& name, const SettingValue& value) {
                        settings[name] = value;
                    } };
        }

        [[nodiscard]] float number(const std::string& name) const
        {
            return std::get<float>(settings.at(name));
        }
    };
}

TEST_CASE("SessionTracker: the end of the session puts every held setting back")
{
    FakeGame game;
    ActionRegistry registry;
    SaveHolds holds;
    HeldSettings settings;
    settings.setAccess(game.access());
    SessionTracker tracker(registry, holds, settings);
    settings.hold("fJumpHeightMin", 300.0f);
    settings.hold("fAVDCarryWeightBase", 999999.0f);

    tracker.clear();

    CHECK(settings.held().empty());
    CHECK_THAT(game.number("fJumpHeightMin"), Catch::Matchers::WithinAbs(90.0f, 0.0001f));
    CHECK_THAT(game.number("fAVDCarryWeightBase"), Catch::Matchers::WithinAbs(200.0f, 0.0001f));
}

TEST_CASE("SessionTracker: a checkpoint the mod loaded keeps every setting held")
{
    FakeGame game;
    ActionRegistry registry;
    SaveHolds holds;
    HeldSettings settings;
    settings.setAccess(game.access());
    SessionTracker tracker(registry, holds, settings);
    settings.hold("fJumpHeightMin", 300.0f);

    tracker.keepForOwnLoad();
    // a script mod writes its own value after the load, which keepHeld writes over
    game.settings["fJumpHeightMin"] = 90.0f;
    CHECK(settings.keepHeld() == std::vector<std::string>{ "fJumpHeightMin" });

    CHECK(settings.isHeld("fJumpHeightMin"));
    CHECK_THAT(game.number("fJumpHeightMin"), Catch::Matchers::WithinAbs(300.0f, 0.0001f));
    CHECK(settings.keepHeld().empty());

    // its value from before stays, for the next load or its cheat to put back
    tracker.clear();
    CHECK_THAT(game.number("fJumpHeightMin"), Catch::Matchers::WithinAbs(90.0f, 0.0001f));
}
