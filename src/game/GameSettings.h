#pragma once

#include <optional>

#include "actions/HeldSettings.h"

namespace cheats_tools::game
{
    RE::Setting* findSetting(const char* name);
    float floatSetting(const char* name);
    std::optional<int> intSetting(const char* name);
    actions::SettingAccess settingAccess();
}
