#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string_view>

#include "debugviews/CollisionKinds.h"

using namespace cheats_tools::debugviews;

TEST_CASE("Collision kinds: a body's kind is what moves it, a zone's its layer", "[debugviews]")
{
    CHECK(collisionKindOf(false, false, 1) == CollisionKind::Static);
    CHECK(collisionKindOf(true, false, 4) == CollisionKind::Physics);
    CHECK(collisionKindOf(false, true, 8) == CollisionKind::Animated);
    CHECK(collisionKindOf(false, false, 12) == CollisionKind::Zone);
    CHECK(collisionKindOf(false, true, 22) == CollisionKind::Zone);
}

TEST_CASE("Collision kinds: layers group by what they are for", "[debugviews]")
{
    CHECK(layerGroupOf(1) == LayerGroup::Solid);
    CHECK(layerGroupOf(3) == LayerGroup::SeeThrough);
    CHECK(layerGroupOf(27) == LayerGroup::InvisibleWall);
    CHECK(layerGroupOf(29) == LayerGroup::Loose);
    CHECK(layerGroupOf(32) == LayerGroup::Actor);
    CHECK(layerGroupOf(15) == LayerGroup::NoCollision);
    // none, and one a plugin adds
    CHECK(layerGroupOf(0) == LayerGroup::Other);
    CHECK(layerGroupOf(48) == LayerGroup::Other);
}

TEST_CASE("Collision kinds: each kind has an id, each group an id and a color of its own", "[debugviews]")
{
    std::set<std::string_view> kinds;
    for (const auto kind : COLLISION_KINDS) {
        kinds.insert(collisionKindId(kind));
    }
    CHECK(kinds.size() == COLLISION_KINDS.size());

    std::set<std::string_view> groups;
    std::set<int> colors;
    for (const auto group : LAYER_GROUPS) {
        groups.insert(layerGroupId(group));
        const auto [r, g, b] = layerGroupColor(group);
        colors.insert(r << 16 | g << 8 | b);
    }
    CHECK(groups.size() == LAYER_GROUPS.size());
    CHECK(colors.size() == LAYER_GROUPS.size());
}
