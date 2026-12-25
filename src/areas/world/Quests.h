#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "QuestOrigin.h"
#include "core/common/BackgroundRead.h"
#include "core/game/ScriptValues.h"
#include "world/QuestIndex.h"

namespace cheats_tools::areas::world
{
    void setQuestDataLoaded();
    cheats_tools::world::QuestIndex* questIndex(f4cf::common::Await await);
    RE::TESQuest* questForm(std::uint32_t formId);
    cheats_tools::world::QuestState questState(RE::TESQuest& quest);
    std::optional<cheats_tools::world::QuestState> readQuestState(std::uint32_t formId);
    std::optional<cheats_tools::world::QuestProgress> readQuestProgress(std::uint32_t formId);
    std::vector<cheats_tools::world::StageLog> readStageLogs(std::uint32_t formId);
    std::vector<f4cf::game::AttachedScript> readQuestScripts(std::uint32_t formId);
    QuestOrigin readQuestOrigin(std::uint32_t formId);
}
