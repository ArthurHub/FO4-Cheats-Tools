#pragma once

#include <nlohmann/json.hpp>

namespace cheats_tools::game::entry_points
{
    using EntryPoint = RE::BGSEntryPoint::ENTRY_POINT;

    bool install();
    bool installed();
    std::string failure();

    void setPlayerResult(EntryPoint entryPoint, float value);
    void clearPlayerResult(EntryPoint entryPoint);
    bool hasPlayerResult(EntryPoint entryPoint);

    nlohmann::json readEntryPoints(const nlohmann::json& args);
}
