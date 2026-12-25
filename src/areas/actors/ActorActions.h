#pragma once

#include <filesystem>
#include <vector>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "actors/NpcIndex.h"
#include "actors/SpawnRegistry.h"
#include "core/common/BackgroundRead.h"

namespace cheats_tools::areas::actors
{
    // persistent: places `count` (1 to 25) of an NPC (`npc`, its record) in front of the player, `as` ally, default or
    // foe; a Unique NPC's copy spawns as its record has it
    inline constexpr auto SPAWN = "actors.spawn";
    // persistent: disables and marks for deletion the references of one spawn of the session (`spawn`, its number),
    // refused for the power armor frame the player is in, or of every spawn but that frame
    inline constexpr auto REMOVE_SPAWN = cheats_tools::actors::REMOVE_SPAWN_ACTION;
    inline constexpr auto REMOVE_SPAWNED = cheats_tools::actors::REMOVE_SPAWNED_ACTION;

    void registerActorActions(actions::ActionRegistry& registry, const std::filesystem::path& commonNpcsFile, cheats_tools::actors::SpawnRegistry& spawns);
    void setGameDataLoaded();
    void onSessionLoaded();
    cheats_tools::actors::NpcIndex* npcIndex(f4cf::common::Await await);
    void reloadCommonNpcs();
    void onFrameUpdate();
    nlohmann::json readNpcs(const nlohmann::json& args);
    nlohmann::json readSpawned();
    cheats_tools::actors::SpawnStates spawnStates(const cheats_tools::actors::Spawn& spawn);
    int addPlaced(cheats_tools::actors::Spawn spawn, const std::vector<RE::ObjectRefHandle>& placed);
    bool removeSpawnedReference(std::uint32_t formId);
    void setSpawnDisabled(std::uint32_t formId, bool disabled);
    void setBeforeRemove(std::function<void(cheats_tools::actors::SpawnKind kind, RE::TESObjectREFR& reference)> beforeRemove);
}
