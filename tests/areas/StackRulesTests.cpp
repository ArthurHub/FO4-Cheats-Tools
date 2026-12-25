#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "areas/items/StackRules.h"

using namespace cheats_tools::areas::items;

namespace
{
    constexpr std::uint32_t RIFLE = 0x463F;
    constexpr std::uint32_t PISTOL = 0x4822;
    constexpr std::uint32_t SCOPE = 0x100;
    constexpr std::uint32_t RAPID = 0x200;

    /**
     * A stack of an item: its place, whether it is equipped, its mods, its legendary effect and how many it holds.
     */
    struct Made
    {
        std::uint32_t place = 0;
        bool equipped = false;
        std::vector<std::uint32_t> mods;
        std::uint32_t legendary = 0;
        std::uint32_t count = 1;
        std::string name = "Rifle";
    };

    ModStack stackOf(const std::uint32_t formId, const Made& made)
    {
        ModStack stack{ .formId = formId, .stack = made.place, .count = made.count, .name = made.name, .equipped = made.equipped, .legendary = made.legendary };
        stack.target.attached = made.mods;
        return stack;
    }
}

TEST_CASE("StackRules: a run's stack is the one at its place, or the equipped one, else the first")
{
    // the held one is read first, whatever its place
    const std::vector stacks{ stackOf(PISTOL, { .place = 0, .equipped = true }), stackOf(RIFLE, { .place = 2 }), stackOf(RIFLE, { .place = 1 }) };

    CHECK(givenStack(stacks, RIFLE, 2) == &stacks[1]);
    CHECK(givenStack(stacks, RIFLE, -1) == &stacks[2]);
    CHECK(givenStack(stacks, PISTOL, -1) == &stacks[0]);
    CHECK(givenStack(stacks, RIFLE, 0) == nullptr);
    CHECK(givenStack(stacks, 0x1234, -1) == nullptr);

    const std::vector held{ stackOf(RIFLE, { .place = 1, .equipped = true }), stackOf(RIFLE, { .place = 0 }) };
    CHECK(givenStack(held, RIFLE, -1) == &held[0]);
}

TEST_CASE("StackRules: Equip takes the first stack not equipped, or the one named")
{
    const std::vector stacks{ stackOf(RIFLE, { .place = 1, .equipped = true }), stackOf(RIFLE, { .place = 0 }), stackOf(PISTOL, { .place = 0, .equipped = true }) };

    CHECK(stackToEquip(stacks, RIFLE, -1) == &stacks[1]);
    CHECK(stackToEquip(stacks, RIFLE, 1) == &stacks[0]);
    // all equipped, which the run says
    CHECK(stackToEquip(stacks, PISTOL, -1) == &stacks[2]);
    CHECK(stackToEquip(stacks, RIFLE, 5) == nullptr);
}

TEST_CASE("StackRules: a mod attached is waited for until a stack has it, equipped as the one it went on")
{
    const std::vector before{ stackOf(RIFLE, { .place = 0, .equipped = true }), stackOf(RIFLE, { .place = 1 }) };
    const auto change = StackChange::attached(before, before[0], SCOPE);

    CHECK(change.seen(before).step == ChangeStep::NotWritten);
    CHECK(change.seen({}).step == ChangeStep::NotWritten);

    // taken off to be written, and not on again yet
    const std::vector off{ stackOf(RIFLE, { .place = 0, .mods = { SCOPE } }), stackOf(RIFLE, { .place = 1 }) };
    CHECK(change.seen(off).step == ChangeStep::NotEquipped);
    CHECK(change.seen(off).stack == nullptr);

    const std::vector on{ stackOf(RIFLE, { .place = 0, .equipped = true, .mods = { SCOPE } }), stackOf(RIFLE, { .place = 1 }) };
    CHECK(change.seen(on).step == ChangeStep::Made);
    CHECK(change.seen(on).stack == &on[0]);

    // another item with the mod is none of it
    const std::vector other{ stackOf(PISTOL, { .equipped = true, .mods = { SCOPE } }) };
    CHECK(change.seen(other).step == ChangeStep::NotWritten);
}

TEST_CASE("StackRules: a mod attached to one more of an item that has some is seen as it is written, also where it joins them")
{
    const std::vector before{ stackOf(RIFLE, { .place = 0, .mods = { SCOPE }, .count = 2 }), stackOf(RIFLE, { .place = 1, .count = 3 }) };
    const auto change = StackChange::attached(before, before[1], SCOPE);
    // those that had it are not taken for the one written
    CHECK(change.seen(before).step == ChangeStep::NotWritten);

    const std::vector joined{ stackOf(RIFLE, { .place = 0, .mods = { SCOPE }, .count = 3 }), stackOf(RIFLE, { .place = 1, .count = 2 }) };
    CHECK(change.seen(joined).step == ChangeStep::Made);
    CHECK(change.seen(joined).stack == &joined[0]);
}

TEST_CASE("StackRules: a legendary effect removed is waited for until one fewer has it")
{
    const std::vector before{ stackOf(RIFLE, { .place = 0, .equipped = true, .legendary = RAPID }),
        stackOf(RIFLE, { .place = 1, .legendary = RAPID }),
        stackOf(RIFLE, { .place = 2, .equipped = true }) };
    const auto change = StackChange::legendaryRemoved(before, before[0]);

    CHECK(change.seen(before).step == ChangeStep::NotWritten);

    const std::vector off{ stackOf(RIFLE, { .place = 0 }), stackOf(RIFLE, { .place = 1, .legendary = RAPID }) };
    CHECK(change.seen(off).step == ChangeStep::NotEquipped);

    const std::vector on{ stackOf(RIFLE, { .place = 0, .equipped = true }), stackOf(RIFLE, { .place = 1, .legendary = RAPID }) };
    CHECK(change.seen(on).step == ChangeStep::Made);
    CHECK(change.seen(on).stack == &on[0]);
}

TEST_CASE("StackRules: a copy added is found by the build that grew, with the mod or the name it was given")
{
    const std::vector before{ stackOf(RIFLE, { .place = 0, .equipped = true, .mods = { RAPID, SCOPE } }), stackOf(RIFLE, { .place = 1 }) };
    const auto builds = buildsOf(before, RIFLE);
    CHECK(builds.size() == 2);
    CHECK_FALSE(grownBuild(builds, builds, 0));

    const std::vector added{ stackOf(RIFLE, { .place = 0, .equipped = true, .mods = { RAPID, SCOPE } }), stackOf(RIFLE, { .place = 1, .count = 2 }) };
    const auto grown = grownBuild(builds, buildsOf(added, RIFLE), 0);
    REQUIRE(grown);
    CHECK(grown->mods.empty());
    CHECK_FALSE(grownBuild(builds, buildsOf(added, RIFLE), SCOPE));
    CHECK_FALSE(grownBuild(builds, buildsOf(added, RIFLE), 0, "My rifle"));

    // the mods of a build are a set, in any order
    const std::vector modded{ stackOf(RIFLE, { .place = 0, .equipped = true, .mods = { RAPID, SCOPE } }),
        stackOf(RIFLE, { .place = 1 }),
        stackOf(RIFLE, { .place = 2, .mods = { SCOPE, RAPID } }) };
    const auto both = grownBuild(builds, buildsOf(modded, RIFLE), SCOPE);
    REQUIRE(both);
    // the copy in the bag, not the one held
    CHECK(stackOfBuild(modded, RIFLE, *both) == &modded[2]);
    CHECK(stackOfBuild(modded, PISTOL, *both) == nullptr);
}
