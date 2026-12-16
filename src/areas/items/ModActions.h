#pragma once

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "ModStack.h"
#include "actions/ActionRegistry.h"
#include "core/common/BackgroundRead.h"

namespace cheats_tools::areas::items
{
    // the ids of the mods' actions
    inline constexpr auto ATTACH_MOD = "items.attachMod";
    inline constexpr auto REMOVE_LEGENDARY = "items.removeLegendary";
    inline constexpr auto EQUIP = "items.equip";

    // how long an attach, a legendary effect's removal and an equip wait for the game to make them
    inline constexpr std::chrono::milliseconds MOD_TIMEOUT{ 5000 };

    /**
     * What adding a kit's copies one at a time made: how many copies, and how many of their mods and names were skipped.
     */
    struct KitCopies
    {
        int copies = 0;
        int modsSkipped = 0;
        int namesSkipped = 0;
    };

    void registerModActions(actions::ActionRegistry& registry);
    const cheats_tools::items::ModIndex* modIndex(f4cf::common::Await await);
    std::vector<ModStack> modStacks();
    KitCopies addKitCopies(RE::PlayerCharacter& player, RE::TESBoundObject& object, int count, const std::vector<std::optional<std::size_t>>& mods, const std::string& name,
        bool withAmmo);
}
