#pragma once

#include <functional>
#include <optional>
#include <string>

#include <imgui.h>

#include "actions/Action.h"
#include "ui/HelpLine.h"

namespace cheats_tools::areas::pointing
{
    // a spawn's parameter that says where it goes: a Where's id, or empty for the choice of the panel's Where row
    inline constexpr auto WHERE_PARAM = "where";
    // the key of the Where row, its texts and its target
    inline constexpr auto WHERE_KEY = "pointing.where";

    /**
     * What a spawn's rows count from: a place and the way they go from it, in radians clockwise from the north, as from a
     * player who stands there and looks that way.
     */
    struct PlaceOrigin
    {
        RE::NiPoint3 position;
        float heading = 0.0f;
    };

    actions::ParamDef whereParam();
    actions::ActionResult placeWhere(const actions::Params& params, const std::string& name, std::function<actions::ActionResult(const PlaceOrigin&)> place);
    actions::ActionResult placeWithPreview(RE::TESBoundObject& object, const std::string& name,
        std::function<actions::ActionResult(const RE::NiPoint3& position, float heading)> place);
    std::optional<ui::PointedRow> drawWhere(const ImVec2& pos);
}
