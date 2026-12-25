#pragma once

#include <functional>
#include <optional>
#include <string>

#include "actions/Switches.h"

namespace cheats_tools::areas::player
{
    /**
     * A cheat on the player that is on or off: `turn` does it and gives what went wrong, none where it is done, and `isOn`
     * whether it is on now. `whyNotOn` is why this cheat can't be turned on, beside that no game is loaded, which every one
     * needs; turning one off always runs.
     */
    struct CheatSwitch
    {
        std::string id;
        std::function<std::optional<actions::ActionResult>(bool on)> turn;
        std::function<bool()> isOn;
        std::function<std::string()> whyNotOn;
    };

    actions::Action cheatSwitch(CheatSwitch cheat);
}
