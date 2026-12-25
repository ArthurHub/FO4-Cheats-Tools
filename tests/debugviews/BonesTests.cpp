#include <catch2/catch_test_macros.hpp>

#include "debugviews/Bones.h"

using namespace cheats_tools::debugviews;

TEST_CASE("Bones: a skeleton's bones are drawn, and not the helpers beside them")
{
    CHECK(isDrawnBone("LLeg_Calf"));
    CHECK(isDrawnBone("SPINE2"));
    CHECK_FALSE(isDrawnBone("Chest_skin"));
    CHECK_FALSE(isDrawnBone("Chest_Rear_Skin"));
    CHECK_FALSE(isDrawnBone("LLeg_Calf_Armor1"));
    CHECK_FALSE(isDrawnBone("CamTargetParent"));
    CHECK_FALSE(isDrawnBone(""));
}
