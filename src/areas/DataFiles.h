#pragma once

#include <string>

namespace cheats_tools::areas
{
    bool isFileKnown(const std::string& path);
    bool isFileMissing(const std::string& path);
    bool isTextureMissing(const std::string& path);
    void forgetFiles();
}
