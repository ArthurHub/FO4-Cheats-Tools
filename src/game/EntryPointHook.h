#pragma once

#include <nlohmann/json.hpp>

#include "player/HookCheats.h"

// The hook cheats' results and the devbench `cheats` query, on the framework's perk entry-point hook
// (core/game/PerkEntryPoints).
namespace cheats_tools::game::entry_points
{
    using EntryPoint = RE::BGSEntryPoint::ENTRY_POINT;
    using cheats_tools::player::ResultCondition;
    using cheats_tools::player::ResultMode;

    void setPlayerResult(EntryPoint entryPoint, float value, ResultMode mode = ResultMode::Set, ResultCondition condition = ResultCondition::Always);
    void clearPlayerResult(EntryPoint entryPoint);
    bool hasPlayerResult(EntryPoint entryPoint);

    nlohmann::json readEntryPoints(const nlohmann::json& args);
}
