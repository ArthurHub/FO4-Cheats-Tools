#pragma once

#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "actors/SpawnRegistry.h"
#include "target/NearbyList.h"
#include "target/TargetFacts.h"

namespace cheats_tools::areas::target
{
    // read-only: makes a reference (`reference`, its form ID in hex) what the target's actions act on
    inline constexpr auto PICK = "target.pick";
    // read-only: drops the pick
    inline constexpr auto CLEAR = "target.clear";
    // read-only: has the player point at a reference and makes it the pick, and the console's selection
    inline constexpr auto POINT = "target.point";
    // the pick's parameter
    inline constexpr auto REFERENCE_PARAM = "reference";

    void registerTargetActions(actions::ActionRegistry& registry, const cheats_tools::actors::SpawnRegistry& spawns);
    void onSessionLoaded();
    void dropPick();
    RE::NiPointer<RE::TESObjectREFR> pickedReference();
    std::optional<cheats_tools::target::TargetFacts> readTarget();
    cheats_tools::target::Care careOfReference(RE::TESObjectREFR& reference);
    std::string nameOfReference(RE::TESObjectREFR& reference);
    std::optional<std::vector<cheats_tools::target::NearbyRecord>> scanNearby();
    void drawOutline();
    nlohmann::json readTargetQuery(const nlohmann::json& args);
}
