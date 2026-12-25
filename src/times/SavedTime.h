#pragma once

#include <optional>
#include <string>
#include <string_view>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::times
{
    /**
     * A date and time by the computer's clock, as the mod's files keep when a thing was saved.
     */
    struct SavedTime
    {
        int year = 0;
        int month = 0;
        int day = 0;
        int hour = 0;
        int minute = 0;
        int second = 0;
    };

    SavedTime timeNow();
    std::string savedText(const SavedTime& time);
    std::optional<SavedTime> parseSaved(std::string_view text);
    std::string clockText(const SavedTime& time);
}
