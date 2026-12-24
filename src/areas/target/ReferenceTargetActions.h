#pragma once

#include <optional>
#include <string>

#include "actions/ActionRegistry.h"

namespace cheats_tools::areas::target
{
    // persistent, on whatever is picked: the player moved to it, and it activated as the player would, each of which
    // minimizes the panel
    inline constexpr auto GO_TO = "target.goTo";
    inline constexpr auto ACTIVATE = "target.activate";
    // read-only: makes it the console's selected reference
    inline constexpr auto SELECT_IN_CONSOLE = "target.selectInConsole";
    // persistent, `value` 0 or 1: whether it is in the world
    inline constexpr auto ENABLED = "target.enabled";
    // destructive: deletes it
    inline constexpr auto DELETE_REFERENCE = "target.delete";
    // persistent, on a picked door, container or terminal; Unlock with nothing picked on the nearest locked one. The lock
    // is `value`: 0 unlocked, then the levels of LOCK_LEVELS
    inline constexpr auto UNLOCK = "target.unlock";
    inline constexpr auto LOCK = "target.lock";
    // persistent, on a picked thing: `value` 0 nobody's, 1 the player's, 2 Covenant's
    inline constexpr auto OWNER = "target.owner";

    /**
     * What Inspect says of a thing's lock or owner: its value, and what follows it muted, empty for none.
     */
    struct StateText
    {
        std::string value;
        std::string note;
    };

    std::optional<StateText> lockState(RE::TESObjectREFR& reference);
    StateText ownerState(RE::TESObjectREFR& reference);
    void registerReferenceTargetActions(actions::ActionRegistry& registry);
}
