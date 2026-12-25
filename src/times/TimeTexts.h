#pragma once

#include <string>

#include "SavedTime.h"

namespace cheats_tools::times
{
    std::string dateText(const SavedTime& time, const SavedTime& today);
    std::string shortDateText(const SavedTime& time);
}
