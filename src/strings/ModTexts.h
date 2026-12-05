#pragma once

#include <filesystem>
#include <string_view>

#include "core/common/Texts.h"

namespace cheats_tools::strings
{
    void loadTexts(std::string_view language, const std::filesystem::path& folder = f4cf::common::Texts::translationsFolder());
}
