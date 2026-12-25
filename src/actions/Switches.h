#pragma once

#include <functional>
#include <string>

#include "Action.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::actions
{
    /**
     * What a switch brings of its own, a temporary action that is on or off; the rest of its action is the same for every
     * switch. `turn` turns it on or off and tells the result, and `isOn` is the game's state, or the mod's. `whyNotOn` is
     * why it can't be turned on now, empty where it can: while it is off, it refuses the run and disables the row.
     * `onName` and `isOverride` are the action's.
     */
    struct Switch
    {
        std::string id;
        std::function<ActionResult(bool on)> turn;
        std::function<bool()> isOn;
        std::function<std::string()> whyNotOn;
        std::function<std::string()> onName;
        bool isOverride = false;
    };

    Action switchAction(Switch made);
    ActionResult switchResult(std::string message, bool on);
}
