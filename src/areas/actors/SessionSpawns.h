#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "actors/SpawnRegistry.h"

// The session's spawns in the game: every NPC, frame, settler, workbench and object the mod placed goes through
// `keepSpawn`, and only here is one of them removed. The registry (actors/SpawnRegistry.h) has them by form ID; this has
// the handles that tell whether a form ID still names what was placed.
namespace cheats_tools::areas::actors
{
    // persistent: disables and marks for deletion the references of one spawn of the session (`spawn`, its number),
    // refused for the power armor frame the player is in, or of every spawn but that frame
    inline constexpr auto REMOVE_SPAWN = cheats_tools::actors::REMOVE_SPAWN_ACTION;
    inline constexpr auto REMOVE_SPAWNED = cheats_tools::actors::REMOVE_SPAWNED_ACTION;

    // what an area does with a reference it placed before it is removed (a settler taken out of its settlement)
    using BeforeRemove = std::function<void(RE::TESObjectREFR& reference)>;

    void registerSpawnedActions(actions::ActionRegistry& registry, cheats_tools::actors::SpawnRegistry& spawns);
    int keepSpawn(cheats_tools::actors::Spawn spawn, const std::vector<RE::ObjectRefHandle>& placed, BeforeRemove beforeRemove = {});
    [[nodiscard]] bool isSpawned(std::uint32_t formId);
    bool removeSpawnedReference(std::uint32_t formId);
    void setSpawnDisabled(std::uint32_t formId, bool disabled);
    void forgetGoneSpawns();
    void onSpawnsSessionLoaded();
    cheats_tools::actors::SpawnStates spawnStates(const cheats_tools::actors::Spawn& spawn);
    nlohmann::json readSpawned();
}
