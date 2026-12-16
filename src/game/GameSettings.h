#pragma once

#include <optional>

#include "actions/HeldSettings.h"

namespace cheats_tools::game
{
    float floatSetting(const char* name);
    std::optional<int> intSetting(const char* name);
    actions::SettingAccess settingAccess();
}
