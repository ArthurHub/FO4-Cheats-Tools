#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>

#include "items/ItemEdits.h"

using namespace cheats_tools::items;
using cheats_tools::settings::sameValue;

TEST_CASE("ItemEdits: every stat has an id of its own, a kind of item and limits")
{
    std::set<std::string_view> ids;
    for (const auto& def : statDefs()) {
        CHECK(ids.insert(def.id).second);
        CHECK(def.kinds != 0);
        CHECK(def.min < def.max);
        CHECK(statDef(def.id) == &def);
    }
    CHECK(statDef("nothing") == nullptr);
    REQUIRE(statDef("type:00060A85"));
    CHECK(statDef("type:00060A85")->whole);
}

TEST_CASE("ItemEdits: a stat takes a number of its kind within its limits")
{
    const auto damage = readStat(*statDef("damage"), "45");
    REQUIRE(damage.value);
    CHECK(std::get<std::int32_t>(*damage.value) == 45);
    CHECK_FALSE(readStat(*statDef("damage"), "4.5").value);
    CHECK_FALSE(readStat(*statDef("damage"), "4.5").limits);
    CHECK(readStat(*statDef("damage"), "70000").limits);
    CHECK(readStat(*statDef("damage"), "-1").limits);

    const auto speed = readStat(*statDef("speed"), "1.5");
    REQUIRE(speed.value);
    CHECK(sameValue(*speed.value, 1.5f));
    CHECK(readStat(*statDef("speed"), "0.01").value);
    // the game divides by it
    CHECK(readStat(*statDef("speed"), "0").limits);
    CHECK_FALSE(readStat(*statDef("speed"), "fast").value);
}

TEST_CASE("ItemEdits: a changed stat keeps the value from before its first change")
{
    ItemEdits edits;
    edits.set("damage", 30, 45);
    edits.set("damage", 45, 60);
    REQUIRE(edits.find("damage"));
    CHECK(std::get<std::int32_t>(edits.find("damage")->original) == 30);
    CHECK(std::get<std::int32_t>(edits.find("damage")->value) == 60);

    // given its own value again it is not changed
    edits.set("damage", 60, 30);
    CHECK(edits.all().empty());

    edits.set("speed", 1.0f, 2.0f);
    CHECK_FALSE(edits.reset("damage"));
    CHECK(edits.reset("speed"));
    CHECK(edits.all().empty());
}
