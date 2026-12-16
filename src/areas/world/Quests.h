#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "areas/LoadOrderIndex.h"
#include "world/QuestIndex.h"

namespace cheats_tools::areas::world
{
    void setQuestDataLoaded();
    cheats_tools::world::QuestIndex* questIndex(Await await);
    RE::TESQuest* questForm(std::uint32_t formId);
    cheats_tools::world::QuestState questState(RE::TESQuest& quest);
    std::optional<cheats_tools::world::QuestState> readQuestState(std::uint32_t formId);
    std::optional<cheats_tools::world::QuestProgress> readQuestProgress(std::uint32_t formId);
    std::vector<cheats_tools::world::StageLog> readStageLogs(std::uint32_t formId);
}
