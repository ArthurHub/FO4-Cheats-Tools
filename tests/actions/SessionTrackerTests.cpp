#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <string>

#include "actions/SessionTracker.h"

using namespace cheats_tools::actions;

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

TEST_CASE("SessionTracker: a checkpoint the mod loaded keeps what was on to turn on again, and the last action, not the spawns")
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
    REQUIRE(tracker.lastAction());
    CHECK(tracker.lastAction()->action == "items.add");

    // the load turned them off in the game
    godMode.on = noClip.on = false;
    const auto entries = tracker.turnBackOn(kept);

    REQUIRE(entries.size() == 2);
    CHECK(entries[0].result.isDone());
    CHECK(godMode.on);
    CHECK(noClip.on);
    CHECK(ids(tracker.onActions()) == std::vector<std::string>{ "player.noClip", "player.godMode" });
    CHECK(tracker.lastAction()->action == "items.add");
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

TEST_CASE("SessionTracker: the last action is the last run of a persistent action a favorite can keep, whatever its result")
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
    registry.add({ .id = "session.save", .actionClass = ActionClass::Persistent, .run = done, .rerun = false });
    registry.add({ .id = "developer.whereAmI", .run = done });

    CHECK_FALSE(tracker.lastAction());
    registry.run("items.add", { { "count", 25 } });
    REQUIRE(tracker.lastAction());
    CHECK(tracker.lastAction()->action == "items.add");
    CHECK(std::get<int>(tracker.lastAction()->params.at("count")) == 25);
    CHECK(tracker.lastAction()->name == "Stimpak ×25");
    CHECK(tracker.lastAction()->result.message == "Added.");
    const auto serial = tracker.lastAction()->serial;

    // a switch, a value, a destructive action, a Remove, a save and a read do not replace it
    registry.run("player.godMode", { { "on", true } });
    registry.run("player.health", { { "value", 50.0f } });
    registry.run("items.removeAll", { { "confirm", true } });
    registry.run("actors.removeSpawn", {});
    registry.run("session.save", {});
    registry.run("developer.whereAmI", {});
    CHECK(tracker.lastAction()->serial == serial);

    // a refused run is kept too, so Rerun tries it again
    refuse = true;
    registry.run("items.add", { { "count", 5 } });
    CHECK(tracker.lastAction()->serial > serial);
    CHECK(tracker.lastAction()->result.status == ResultStatus::Refused);

    tracker.clear();
    CHECK_FALSE(tracker.lastAction());
}

TEST_CASE("SessionTracker: the last action leaves out its targets, so Rerun acts on their default")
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

    REQUIRE(tracker.lastAction());
    CHECK(tracker.lastAction()->params.size() == 1);
    CHECK(std::get<int>(tracker.lastAction()->params.at("mod")) == 7);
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
