#pragma once

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "core/common/BackgroundRead.h"
#include "world/ObjectIndex.h"

namespace cheats_tools::areas::world
{
    // the id of the action that places an object, and its parameter that names it
    inline constexpr auto PLACE_OBJECT = "world.placeObject";
    inline constexpr auto OBJECT_PARAM = "object";

    void registerObjectActions(actions::ActionRegistry& registry);
    const cheats_tools::world::ObjectIndex* objectIndex(f4cf::common::Await await);
    void setObjectDataLoaded();
    nlohmann::json readObjects(const nlohmann::json& args);
}
