#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "actions/ActionRegistry.h"
#include "actions/SessionTracker.h"
#include "session/Checkpoints.h"

namespace cheats_tools::areas::developer
{
    // the ids of the session's actions: Where am I (devbench's), Save (`name`, empty for where the player is) and Rerun
    inline constexpr auto WHERE_AM_I = "developer.whereAmI";
    inline constexpr auto SAVE = "session.save";
    // a checkpoint loaded (`save`, its file's name), destructive and run at once
    inline constexpr auto LOAD = "session.load";
    // a checkpoint's save deleted (`save`, its file's name), destructive, asking first
    inline constexpr auto DELETE_CHECKPOINT = "session.deleteCheckpoint";
    inline constexpr auto RERUN = actions::RERUN_ACTION;

    void registerSessionActions(actions::ActionRegistry& registry, const actions::SessionTracker& tracker, const std::filesystem::path& checkpointsFile);
    [[nodiscard]] bool isSurvival();
    actions::ActionResult loadCheckpoint(const actions::ActionRegistry& registry, const std::string& file);
    actions::ActionResult deleteCheckpoint(const actions::ActionRegistry& registry, const std::string& file);
    std::optional<std::string> takeOwnLoad(std::string_view loading);
    nlohmann::json readCheckpointsJson();
    std::string currentPlayerIdText();
    std::vector<std::string> savedGames();
    session::CheckpointsRead readCheckpointsFile();
}
