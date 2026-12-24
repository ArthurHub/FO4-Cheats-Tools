#include "Inspection.h"

#include <cmath>
#include <format>
#include <numbers>
#include <utility>

namespace
{
    /**
     * A coordinate with one decimal and a space between thousands, "-11 482.0".
     */
    std::string coordinateText(const float value)
    {
        auto text = std::format("{:.1f}", std::fabs(value));
        for (auto place = static_cast<int>(text.size()) - 5; place > 0; place -= 3) {
            text.insert(static_cast<std::size_t>(place), " ");
        }
        return value < 0.0f && text != "0.0" ? "-" + text : text;
    }

    /**
     * An angle of radians as degrees from 0 to 360, with one decimal.
     */
    std::string angleText(const float radians)
    {
        double degrees = std::fmod(static_cast<double>(radians) * 180.0 / std::numbers::pi, 360.0);
        // zero too, so a negative zero has no sign: a whole turn is written as none below
        if (degrees <= 0.0) {
            degrees += 360.0;
        }
        const auto text = std::format("{:.1f}\u00B0", degrees);
        // what rounds up to a whole turn is none
        return text.starts_with("360.0") ? "0.0\u00B0" : text;
    }
}

namespace cheats_tools::target
{
    /**
     * A form ID as Inspect writes it: eight hex digits.
     */
    std::string hexId(const std::uint32_t formId)
    {
        return std::format("{:08X}", formId);
    }

    std::string joined(const std::vector<std::string>& parts)
    {
        std::string text;
        for (const auto& part : parts) {
            text += (text.empty() ? "" : ", ") + part;
        }
        return text;
    }

    std::string positionText(const float x, const float y, const float z)
    {
        return joined({ coordinateText(x), coordinateText(y), coordinateText(z) });
    }

    /**
     * A rotation of radians in degrees, each from 0 to 360.
     */
    std::string rotationText(const float x, const float y, const float z)
    {
        return joined({ angleText(x), angleText(y), angleText(z) });
    }

    /**
     * The plugins of a record: the one that defines it, by its form ID, and of the files the game took the record from the
     * others, in their order. The first of a placed reference's files can be a plugin that changes it.
     */
    PluginChain pluginChain(std::string definedBy, const std::vector<std::string>& files)
    {
        PluginChain chain{ .definedBy = std::move(definedBy) };
        for (const auto& file : files) {
            if (file != chain.definedBy) {
                chain.changedBy.push_back(file);
            }
        }
        return chain;
    }
}
