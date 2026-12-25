#pragma once

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"

namespace cheats_tools::areas::developer::debugviews
{
    inline constexpr auto BOUNDS = "debug.bounds";
    inline constexpr auto AXES = "debug.axes";
    inline constexpr auto NAMES = "debug.names";
    inline constexpr auto MARKERS = "debug.markers";
    inline constexpr auto VOLUMES = "debug.volumes";
    inline constexpr auto PRECOMBINED = "debug.precombined";
    inline constexpr auto MISSING_MODELS = "debug.missingModels";
    // of the target's pick, where it is an actor
    inline constexpr auto SKELETON = "debug.skeleton";
    inline constexpr auto BONE_NAMES = "debug.boneNames";
    inline constexpr auto KINDS = "debug.kinds";
    inline constexpr auto WITHIN = "debug.within";

    void registerDebugViewsActions(actions::ActionRegistry& registry);
    void onReferenceViewsFrameUpdate();
    void onReferenceViewsSessionLoaded();
    nlohmann::json readReferenceViews();
    void drawKindsLegend(float width);
}
