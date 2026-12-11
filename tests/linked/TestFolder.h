#pragma once

#include <filesystem>
#include <format>
#include <functional>
#include <string>
#include <string_view>

#include <catch2/interfaces/catch_interfaces_capture.hpp>

// A temp folder of the test case running, for a test that writes files: ctest runs a file's cases at once, each in a
// process of its own, so a folder the cases share would have one remove another's files.
namespace test_folder
{
    /**
     * The folder of the test case running under `area` in the temp folder, named by a hash of the case's name, so it
     * is the same at each run and no other case's.
     */
    inline std::filesystem::path caseFolder(const std::string_view area)
    {
        const auto name = Catch::getResultCapture().getCurrentTestName();
        return std::filesystem::temp_directory_path() / "CheatsToolsFO4VR-tests" / area / std::format("{:016x}", std::hash<std::string>{}(name));
    }
}
