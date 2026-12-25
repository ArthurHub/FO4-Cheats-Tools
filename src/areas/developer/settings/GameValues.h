#pragma once

#include <optional>
#include <string>
#include <vector>

#include "actions/ActionRegistry.h"
#include "core/common/BackgroundRead.h"
#include "core/game/HeldSettings.h"
#include "settings/GlobalIndex.h"
#include "settings/SettingIndex.h"
#include "settings/SettingValues.h"
#include "tool/DevBenchTool.h"

namespace cheats_tools::areas::developer::settings
{
    inline constexpr auto SET_GLOBAL = "developer.setGlobal";
    inline constexpr auto RESET_GLOBAL = "developer.resetGlobal";
    inline constexpr auto SET_SETTING = "developer.setSetting";
    inline constexpr auto RESET_SETTING = "developer.resetSetting";

    void registerValueActions(actions::ActionRegistry& registry, f4cf::game::HeldSettings& settings);
    void setGameDataLoaded();
    void onValuesSessionLoaded();

    const cheats_tools::settings::GlobalIndex* globalIndex(f4cf::common::Await await);
    const cheats_tools::settings::SettingIndex* settingIndex(f4cf::common::Await await);
    float globalValue(const cheats_tools::settings::Global& global);
    std::optional<float> globalStart(const cheats_tools::settings::Global& global);
    cheats_tools::settings::SettingValue settingValue(const cheats_tools::settings::Setting& setting);
    std::optional<cheats_tools::settings::SettingValue> settingStart(const cheats_tools::settings::Setting& setting);

    std::vector<std::string> changedGlobalLines();

    void addValueQueries(tool::DevBenchTool& tool);
}
