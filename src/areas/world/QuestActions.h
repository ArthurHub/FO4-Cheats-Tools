#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "actions/ActionRegistry.h"

namespace cheats_tools::areas::world
{
    // a stage set, destructive and pending until it is done: `quest` (a form) and `stage`; it starts a quest that does
    // not run
    inline constexpr auto SET_QUEST_STAGE = "quest.setStage";
    // the lifecycle, destructive, each `quest`: Start pending until it runs, Stop, Complete (the completed flag alone)
    // and Reset, each as its console command
    inline constexpr auto START_QUEST = "quest.start";
    inline constexpr auto STOP_QUEST = "quest.stop";
    inline constexpr auto COMPLETE_QUEST = "quest.complete";
    inline constexpr auto RESET_QUEST = "quest.reset";
    // an objective of a running quest completed or failed, persistent, at once: `quest` and `objective`, its index
    inline constexpr auto COMPLETE_OBJECTIVE = "quest.completeObjective";
    inline constexpr auto FAIL_OBJECTIVE = "quest.failObjective";
    // an objective of a running quest not shown yet shown, persistent, at once, as the console's setobjectivedisplayed:
    // `quest` and `objective`
    inline constexpr auto SHOW_OBJECTIVE = "quest.showObjective";
    // the player moved to where the compass points for `quest`, persistent, as the console's movetoqt; a move, which
    // minimizes the panel
    inline constexpr auto GO_TO_QUEST_TARGET = "quest.goToTarget";

    void registerQuestActions(actions::ActionRegistry& registry);
    std::string questName(RE::TESQuest& quest);
    RE::TESObjectREFR* questTarget(RE::TESQuest& quest);
    std::optional<std::string> questTargetPlace(std::uint32_t formId);
}
