#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "actions/Action.h"

namespace cheats_tools::areas::pointing
{
    /**
     * What a press took: where the ray met the world, and the reference it is of, none for the land and the cell's merged
     * geometry; of a run with a preview, where what it places goes, and the way it faces, in radians clockwise from the
     * north.
     */
    struct Aimed
    {
        RE::NiPoint3 position;
        RE::NiPointer<RE::TESObjectREFR> reference;
        float heading = 0.0f;
    };

    /**
     * What a run places, shown as its box where the ray is, standing on the ground there, and turned by the player: its
     * record's bounds, and where its front is from its heading, in radians, which starts toward the player.
     */
    struct AimPreview
    {
        RE::NiPoint3 low;
        RE::NiPoint3 high;
        float front = 0.0f;
    };

    /**
     * What a run asks the player to point at: a thing, to pick it, one behind another as they press again, or a spot of the
     * world. `waiting` is what the help line says meanwhile, `press` the text key of what a press does, and `then` the run
     * itself, given what was pressed; it may answer pending in turn. With a `preview`, what is placed is shown there.
     */
    struct Aim
    {
        bool thing = false;
        std::string waiting;
        std::string press;
        std::function<actions::ActionResult(const Aimed&)> then;
        std::optional<AimPreview> preview;
    };

    actions::ActionResult aim(Aim aim);
    void setAimListener(std::function<void(bool aiming)> listener);
    void setPicked(std::function<std::uint32_t()> picked);
    void setUnseenToo(bool on);
    bool unseenToo();
    RE::NiPoint3 standingSpot(const Aimed& aimed);
    nlohmann::json readPointing();
}
