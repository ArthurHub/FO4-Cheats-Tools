#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include <nlohmann/json.hpp>

#include "actions/Action.h"

namespace cheats_tools::areas::pointing
{
    /**
     * What a press took: where the ray met the world, and the reference it is of, none for the land and the cell's merged
     * geometry.
     */
    struct Aimed
    {
        RE::NiPoint3 position;
        RE::NiPointer<RE::TESObjectREFR> reference;
    };

    /**
     * What a run asks the player to point at: a thing, to pick it, one behind another as they press again, or a spot of the
     * world. `waiting` is what the help line says meanwhile, `press` the text key of what a press does, and `then` the run
     * itself, given what was pressed; it may answer pending in turn.
     */
    struct Aim
    {
        bool thing = false;
        std::string waiting;
        std::string press;
        std::function<actions::ActionResult(const Aimed&)> then;
    };

    actions::ActionResult aim(Aim aim);
    void setAimListener(std::function<void(bool aiming)> listener);
    void setPicked(std::function<std::uint32_t()> picked);
    void setUnseenToo(bool on);
    bool unseenToo();
    RE::NiPoint3 standingSpot(const Aimed& aimed);
    nlohmann::json readPointing();
}
