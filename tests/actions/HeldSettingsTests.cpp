#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <map>
#include <string>
#include <vector>

#include "actions/HeldSettings.h"
#include "actions/SessionTracker.h"

using namespace cheats_tools::actions;

namespace
{
    /**
     * The game's settings as the store sees them, by name, with every write recorded.
     */
    struct FakeGame
    {
        std::map<std::string, SettingValue> settings{ { "fJumpHeightMin", 90.0f }, { "fAVDCarryWeightBase", 200.0f }, { "bForceGodMode:VR", false } };
        std::vector<std::string> writes;

        SettingAccess access()
        {
            return { .read = [this](const std::string& name) -> std::optional<SettingValue> {
                        const auto found = settings.find(name);
                        return found == settings.end() ? std::nullopt : std::optional(found->second);
                    },
                .write =
                    [this](const std::string& name, const SettingValue& value) {
                        settings[name] = value;
                        writes.push_back(name);
                    } };
        }

        [[nodiscard]] float number(const std::string& name) const
        {
            return std::get<float>(settings.at(name));
        }
    };
}

TEST_CASE("HeldSettings: holds a setting, and puts back its value from before the first hold")
{
    FakeGame game;
    HeldSettings held;
    held.setAccess(game.access());

    CHECK(held.hold("fJumpHeightMin", 300.0f));
    CHECK(held.hold("fJumpHeightMin", 500.0f));
    CHECK(held.isHeld("fJumpHeightMin"));
    CHECK_THAT(game.number("fJumpHeightMin"), Catch::Matchers::WithinAbs(500.0f, 0.0001f));
    REQUIRE(held.held().size() == 1);
    CHECK(held.held()[0].name == "fJumpHeightMin");
    CHECK_THAT(std::get<float>(held.held()[0].original), Catch::Matchers::WithinAbs(90.0f, 0.0001f));

    held.putBack("fJumpHeightMin");

    CHECK_FALSE(held.isHeld("fJumpHeightMin"));
    CHECK_THAT(game.number("fJumpHeightMin"), Catch::Matchers::WithinAbs(90.0f, 0.0001f));
    CHECK(held.held().empty());
}

TEST_CASE("HeldSettings: a binary setting goes back as it was")
{
    FakeGame game;
    HeldSettings held;
    held.setAccess(game.access());

    CHECK(held.hold("bForceGodMode:VR", true));
    CHECK(std::get<bool>(game.settings.at("bForceGodMode:VR")));

    held.putBack("bForceGodMode:VR");

    CHECK_FALSE(std::get<bool>(game.settings.at("bForceGodMode:VR")));
}

TEST_CASE("HeldSettings: refuses a missing setting, one of another kind, and any before the game side is given")
{
    FakeGame game;
    HeldSettings held;

    CHECK_FALSE(held.hold("fJumpHeightMin", 300.0f));

    held.setAccess(game.access());
    CHECK_FALSE(held.hold("fNoSuchSetting", 1.0f));
    CHECK_FALSE(held.hold("fJumpHeightMin", true));
    CHECK_FALSE(held.hold("bForceGodMode:VR", 1.0f));

    CHECK(held.held().empty());
    CHECK(game.writes.empty());
}

TEST_CASE("HeldSettings: runs a setting's callback after it goes back, and leaves one not held alone")
{
    FakeGame game;
    HeldSettings held;
    held.setAccess(game.access());
    float seenAfterPutBack = 0.0f;
    int putBacks = 0;

    held.hold("fAVDCarryWeightBase", 999999.0f, [&] {
        seenAfterPutBack = game.number("fAVDCarryWeightBase");
        ++putBacks;
    });
    held.putBack("fAVDCarryWeightBase");
    held.putBack("fAVDCarryWeightBase");
    held.putBack("fJumpHeightMin");

    CHECK(putBacks == 1);
    CHECK_THAT(seenAfterPutBack, Catch::Matchers::WithinAbs(200.0f, 0.0001f));
    CHECK(game.writes == std::vector<std::string>{ "fAVDCarryWeightBase", "fAVDCarryWeightBase" });
}

TEST_CASE("HeldSettings: a later hold keeps the first callback unless it gives its own")
{
    FakeGame game;
    HeldSettings held;
    held.setAccess(game.access());
    std::string ran;

    held.hold("fJumpHeightMin", 300.0f, [&] {
        ran = "first";
    });
    held.hold("fJumpHeightMin", 400.0f);
    held.putBack("fJumpHeightMin");
    CHECK(ran == "first");

    held.hold("fJumpHeightMin", 300.0f, [&] {
        ran = "first";
    });
    held.hold("fJumpHeightMin", 400.0f, [&] {
        ran = "second";
    });
    held.putBack("fJumpHeightMin");
    CHECK(ran == "second");
}

TEST_CASE("HeldSettings: puts every setting back at once")
{
    FakeGame game;
    HeldSettings held;
    held.setAccess(game.access());
    int putBacks = 0;

    held.hold("fJumpHeightMin", 300.0f);
    held.hold("fAVDCarryWeightBase", 999999.0f, [&] {
        ++putBacks;
    });
    held.hold("bForceGodMode:VR", true);

    held.putBackAll();

    CHECK(held.held().empty());
    CHECK(putBacks == 1);
    CHECK_THAT(game.number("fJumpHeightMin"), Catch::Matchers::WithinAbs(90.0f, 0.0001f));
    CHECK_THAT(game.number("fAVDCarryWeightBase"), Catch::Matchers::WithinAbs(200.0f, 0.0001f));
    CHECK_FALSE(std::get<bool>(game.settings.at("bForceGodMode:VR")));
}

TEST_CASE("HeldSettings: the end of the session puts every setting back")
{
    FakeGame game;
    ActionRegistry registry;
    SessionTracker tracker(registry);
    tracker.settings().setAccess(game.access());
    tracker.settings().hold("fJumpHeightMin", 300.0f);
    tracker.settings().hold("fAVDCarryWeightBase", 999999.0f);

    tracker.clear();

    CHECK(tracker.settings().held().empty());
    CHECK_THAT(game.number("fJumpHeightMin"), Catch::Matchers::WithinAbs(90.0f, 0.0001f));
    CHECK_THAT(game.number("fAVDCarryWeightBase"), Catch::Matchers::WithinAbs(200.0f, 0.0001f));
}

TEST_CASE("HeldSettings: a checkpoint the mod loaded keeps every setting held")
{
    FakeGame game;
    ActionRegistry registry;
    SessionTracker tracker(registry);
    tracker.settings().setAccess(game.access());
    tracker.settings().hold("fJumpHeightMin", 300.0f);

    tracker.keepForOwnLoad();
    // a script mod writes its own value after the load, which keepHeld writes over
    game.settings["fJumpHeightMin"] = 90.0f;
    CHECK(tracker.settings().keepHeld() == std::vector<std::string>{ "fJumpHeightMin" });

    CHECK(tracker.settings().isHeld("fJumpHeightMin"));
    CHECK_THAT(game.number("fJumpHeightMin"), Catch::Matchers::WithinAbs(300.0f, 0.0001f));
    CHECK(tracker.settings().keepHeld().empty());

    // its value from before stays, for the next load or its cheat to put back
    tracker.clear();
    CHECK_THAT(game.number("fJumpHeightMin"), Catch::Matchers::WithinAbs(90.0f, 0.0001f));
}

TEST_CASE("HeldSettings: keeps a held setting something else changed, and nothing with none held")
{
    FakeGame game;
    HeldSettings held;
    held.setAccess(game.access());
    CHECK(held.keepHeld().empty());

    held.hold("fJumpHeightMin", 300.0f);
    held.hold("bForceGodMode:VR", true);
    game.writes.clear();
    CHECK(held.keepHeld().empty());
    CHECK(game.writes.empty());

    game.settings["fJumpHeightMin"] = 90.0f;
    game.settings["bForceGodMode:VR"] = false;
    CHECK(held.keepHeld() == std::vector<std::string>{ "bForceGodMode:VR", "fJumpHeightMin" });
    CHECK_THAT(game.number("fJumpHeightMin"), Catch::Matchers::WithinAbs(300.0f, 0.0001f));
    CHECK(std::get<bool>(game.settings.at("bForceGodMode:VR")));

    held.putBackAll();
    game.writes.clear();
    CHECK(held.keepHeld().empty());
    CHECK(game.writes.empty());
}
