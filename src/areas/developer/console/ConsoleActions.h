#pragma once

#include <filesystem>

#include "actions/ActionRegistry.h"

namespace cheats_tools::areas::developer::console
{
    inline constexpr auto RUN_COMMAND = "developer.console";
    inline constexpr auto KEEP_SHORTCUT = "developer.console.keep";

    void registerConsoleActions(actions::ActionRegistry& registry, const std::filesystem::path& shortcutsFile);
}
