#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "core/common/BackgroundRead.h"
#include "lists/LeveledIndex.h"

namespace cheats_tools::areas::developer::lists
{
    void setGameDataLoaded();
    const cheats_tools::lists::LeveledIndex* leveledIndex(f4cf::common::Await await);
    std::optional<cheats_tools::lists::LeveledFacts> readFacts(std::uint32_t formId);
    nlohmann::json readLists(const nlohmann::json& args);
}
