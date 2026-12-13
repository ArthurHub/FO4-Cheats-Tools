#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "actions/CheatHolds.h"
#include "actions/SessionTracker.h"

using namespace cheats_tools::actions;

namespace
{
    /**
     * A change a cheat makes in the game, as a keyword on the player: whether it is in the game now, and every step
     * the holds ran, in order.
     */
    struct FakeChange
    {
        bool inGame = false;
        // false: the change cannot be made, as with no player loaded
        bool canApply = true;
        std::vector<std::string> log;

        /**
         * The steps a cheat gives for it; `ownLoadStep` gives an `afterLoad`, `kept` a `keep`.
         */
        HoldSteps steps(const bool ownLoadStep = false, const bool kept = false)
        {
            HoldSteps steps{ .apply =
                                 [this] {
                                     log.emplace_back("apply");
                                     inGame = canApply;
                                     return canApply;
                                 },
                .putBack =
                    [this] {
                        log.emplace_back("putBack");
                        inGame = false;
                    } };
            if (ownLoadStep) {
                steps.afterLoad = [this] {
                    log.emplace_back("afterLoad");
                    inGame = false;
                };
            }
            if (kept) {
                steps.keep = [this] {
                    log.emplace_back("keep");
                };
            }
            return steps;
        }
    };

    using Log = std::vector<std::string>;
}

TEST_CASE("CheatHolds: a hold makes its change, and a release takes it back")
{
    CheatHolds holds;
    FakeChange keyword;

    holds.hold("player.neverBreaks", keyword.steps());

    CHECK(holds.isOn("player.neverBreaks"));
    CHECK(holds.isApplied("player.neverBreaks"));
    CHECK(keyword.inGame);

    holds.release("player.neverBreaks");

    CHECK_FALSE(holds.isOn("player.neverBreaks"));
    CHECK_FALSE(holds.isApplied("player.neverBreaks"));
    CHECK_FALSE(keyword.inGame);
    CHECK(keyword.log == Log{ "apply", "putBack" });

    // one that is not on is left as it is
    holds.release("player.neverBreaks");
    holds.release("player.other");
    CHECK(keyword.log == Log{ "apply", "putBack" });
}

TEST_CASE("CheatHolds: a change that could not be made is on, with nothing to put back")
{
    CheatHolds holds;
    FakeChange keyword{ .canApply = false };

    holds.hold("player.neverBreaks", keyword.steps());

    CHECK(holds.isOn("player.neverBreaks"));
    CHECK_FALSE(holds.isApplied("player.neverBreaks"));

    holds.release("player.neverBreaks");

    CHECK(keyword.log == Log{ "apply" });
}

TEST_CASE("CheatHolds: a hold given again takes back the change of the one before")
{
    CheatHolds holds;
    FakeChange codsworth, piper;

    holds.hold("companions.infiniteAmmo", codsworth.steps());
    holds.hold("companions.infiniteAmmo", piper.steps());

    CHECK_FALSE(codsworth.inGame);
    CHECK(piper.inGame);
    CHECK(codsworth.log == Log{ "apply", "putBack" });

    holds.release("companions.infiniteAmmo");

    CHECK_FALSE(piper.inGame);
    CHECK(codsworth.log == Log{ "apply", "putBack" });
}

TEST_CASE("CheatHolds: a save is written with every change taken back, and each is made again after it")
{
    CheatHolds holds;
    FakeChange keyword, globals;
    holds.hold("player.neverBreaks", keyword.steps());
    holds.hold("player.alwaysLegendary", globals.steps());

    holds.gameSaving();

    CHECK(holds.saving());
    CHECK_FALSE(keyword.inGame);
    CHECK_FALSE(globals.inGame);
    // still on: the switch shows it, and it comes back after the save
    CHECK(holds.isOn("player.neverBreaks"));
    CHECK_FALSE(holds.isApplied("player.neverBreaks"));

    holds.gameSaved();

    CHECK_FALSE(holds.saving());
    CHECK(keyword.inGame);
    CHECK(globals.inGame);
    CHECK(keyword.log == Log{ "apply", "putBack", "apply" });
}

TEST_CASE("CheatHolds: a hold turned on while a save is written is made after it")
{
    CheatHolds holds;
    FakeChange keyword;
    holds.gameSaving();

    holds.hold("player.neverBreaks", keyword.steps());

    CHECK(holds.isOn("player.neverBreaks"));
    CHECK_FALSE(keyword.inGame);
    CHECK(keyword.log.empty());

    holds.gameSaved();

    CHECK(keyword.inGame);
    CHECK(keyword.log == Log{ "apply" });
}

TEST_CASE("CheatHolds: a hold turned off while a save is written stays off after it")
{
    CheatHolds holds;
    FakeChange keyword;
    holds.hold("player.neverBreaks", keyword.steps());
    holds.gameSaving();

    holds.release("player.neverBreaks");
    holds.gameSaved();

    CHECK_FALSE(holds.isOn("player.neverBreaks"));
    CHECK_FALSE(keyword.inGame);
    // taken back once, by the save's start
    CHECK(keyword.log == Log{ "apply", "putBack" });
}

TEST_CASE("CheatHolds: a change that could not be made before a save is tried again after it")
{
    CheatHolds holds;
    FakeChange keyword{ .canApply = false };
    holds.hold("player.neverBreaks", keyword.steps());

    holds.gameSaving();
    keyword.canApply = true;
    holds.gameSaved();

    CHECK(holds.isApplied("player.neverBreaks"));
    CHECK(keyword.log == Log{ "apply", "apply" });
}

TEST_CASE("CheatHolds: a load ends every hold, its change taken back where it was made")
{
    CheatHolds holds;
    FakeChange keyword, notMade{ .canApply = false };
    holds.hold("player.neverBreaks", keyword.steps());
    holds.hold("companions.infiniteAmmo", notMade.steps());

    holds.sessionLoaded();

    CHECK_FALSE(holds.isOn("player.neverBreaks"));
    CHECK_FALSE(holds.isOn("companions.infiniteAmmo"));
    CHECK_FALSE(keyword.inGame);
    CHECK(keyword.log == Log{ "apply", "putBack" });
    CHECK(notMade.log == Log{ "apply" });

    // nothing of them comes back with the next save
    holds.gameSaving();
    holds.gameSaved();
    CHECK(keyword.log == Log{ "apply", "putBack" });
}

TEST_CASE("CheatHolds: a load runs a hold's own step in place of the put back, made or not")
{
    CheatHolds holds;
    FakeChange globals, weapon{ .canApply = false };
    holds.hold("player.alwaysLegendary", globals.steps(true));
    holds.hold("player.weapon", weapon.steps(true));

    holds.sessionLoaded();

    CHECK(globals.log == Log{ "apply", "afterLoad" });
    CHECK(weapon.log == Log{ "apply", "afterLoad" });
}

TEST_CASE("CheatHolds: a load during a save ends the save's wait")
{
    CheatHolds holds;
    FakeChange keyword;
    holds.hold("player.neverBreaks", keyword.steps());
    holds.gameSaving();

    holds.sessionLoaded();

    CHECK_FALSE(holds.saving());
    // taken back by the save's start already
    CHECK(keyword.log == Log{ "apply", "putBack" });

    holds.hold("player.neverBreaks", keyword.steps());
    CHECK(keyword.inGame);
}

TEST_CASE("CheatHolds: a load step that asks about its hold finds it off")
{
    CheatHolds holds;
    bool onAtLoad = true;
    holds.hold("player.weapon",
        { .apply =
                [] {
                    return true;
                },
            .afterLoad =
                [&] {
                    onAtLoad = holds.isOn("player.weapon");
                } });

    holds.sessionLoaded();

    CHECK_FALSE(onAtLoad);
}

TEST_CASE("CheatHolds: keep runs each frame only while the change is made")
{
    CheatHolds holds;
    FakeChange weapon, keyword;
    holds.hold("player.weapon", weapon.steps(false, true));
    holds.hold("player.neverBreaks", keyword.steps());

    holds.keep();
    holds.keep();

    CHECK(weapon.log == Log{ "apply", "keep", "keep" });
    CHECK(keyword.log == Log{ "apply" });

    // not while a save is written
    holds.gameSaving();
    holds.keep();
    CHECK(weapon.log == Log{ "apply", "keep", "keep", "putBack" });

    holds.gameSaved();
    holds.keep();
    CHECK(weapon.log == Log{ "apply", "keep", "keep", "putBack", "apply", "keep" });

    holds.release("player.weapon");
    holds.keep();
    CHECK(weapon.log == Log{ "apply", "keep", "keep", "putBack", "apply", "keep", "putBack" });
}

TEST_CASE("CheatHolds: keep does not run for a change that could not be made")
{
    CheatHolds holds;
    FakeChange weapon{ .canApply = false };
    holds.hold("player.weapon", weapon.steps(false, true));

    holds.keep();

    CHECK(weapon.log == Log{ "apply" });
}

namespace
{
    /**
     * A cheat with a hold, as the game side registers it: its switch holds and releases, and is on while its hold is.
     */
    Action heldCheat(std::string id, CheatHolds& holds, FakeChange& change)
    {
        return { .id = id,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [id, &holds, &change](const Params& params) {
                    if (params.getBool("on")) {
                        holds.hold(id, change.steps());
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

TEST_CASE("CheatHolds: the tracker ends the holds as a save loads")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    FakeChange keyword;
    registry.add(heldCheat("player.neverBreaks", tracker.holds(), keyword));
    registry.run("player.neverBreaks", { { "on", true } });
    REQUIRE(keyword.inGame);

    tracker.clear();

    CHECK_FALSE(keyword.inGame);
    CHECK_FALSE(tracker.holds().isOn("player.neverBreaks"));
    CHECK(tracker.onActions().empty());
}

TEST_CASE("CheatHolds: a checkpoint the mod loads ends the holds, and what was on is held again")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    FakeChange keyword;
    registry.add(heldCheat("player.neverBreaks", tracker.holds(), keyword));
    registry.run("player.neverBreaks", { { "on", true } });

    const auto kept = tracker.keepForOwnLoad();

    CHECK(kept == std::vector<std::string>{ "player.neverBreaks" });
    CHECK_FALSE(keyword.inGame);
    CHECK_FALSE(tracker.holds().isOn("player.neverBreaks"));

    tracker.turnBackOn(kept);

    CHECK(keyword.inGame);
    CHECK(tracker.holds().isApplied("player.neverBreaks"));
    CHECK(keyword.log == Log{ "apply", "putBack", "apply" });
}

TEST_CASE("CheatHolds: Reset releases a cheat's hold through its action")
{
    ActionRegistry registry;
    SessionTracker tracker(registry);
    FakeChange keyword;
    registry.add(heldCheat("player.neverBreaks", tracker.holds(), keyword));
    registry.run("player.neverBreaks", { { "on", true } });

    tracker.resetAll();

    CHECK_FALSE(keyword.inGame);
    CHECK_FALSE(tracker.holds().isOn("player.neverBreaks"));
}
