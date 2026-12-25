#pragma once

#include <filesystem>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "actors/NpcIndex.h"
#include "core/common/BackgroundRead.h"

namespace cheats_tools::areas::actors
{
    // persistent: places `count` (1 to 25) of an NPC (`npc`, its record) in front of the player, `as` ally, default or
    // foe; a Unique NPC's copy spawns as its record has it
    inline constexpr auto SPAWN = "actors.spawn";

    void registerActorActions(actions::ActionRegistry& registry, const std::filesystem::path& commonNpcsFile);
    void onSessionLoaded();
    cheats_tools::actors::NpcIndex* npcIndex(f4cf::common::Await await);
    void reloadCommonNpcs();
    void onFrameUpdate();
    [[nodiscard]] std::size_t pendingFoes();
    nlohmann::json readNpcs(const nlohmann::json& args);
}
