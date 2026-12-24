#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::target
{
    /**
     * A property of Target » Inspect: its id, whose text is its key, its value, and what follows it muted, an editor ID or
     * the kind of cell, empty for none.
     */
    struct InspectLine
    {
        std::string id;
        std::string value;
        std::string note;
    };

    /**
     * A section of Inspect, "reference" or "base", with its properties in order.
     */
    struct InspectSection
    {
        std::string id;
        std::vector<InspectLine> lines;
    };

    /**
     * What Inspect names a plugin's record by: the plugin that adds it, empty for a form made in the game, and those that
     * change it after, in load order.
     */
    struct PluginChain
    {
        std::string definedBy;
        std::vector<std::string> changedBy;
    };

    std::string hexId(std::uint32_t formId);
    std::string joined(const std::vector<std::string>& parts);
    std::string positionText(float x, float y, float z);
    std::string rotationText(float x, float y, float z);
    PluginChain pluginChain(std::string definedBy, const std::vector<std::string>& files);
}
