#include "SavedTime.h"

#include <charconv>
#include <ctime>
#include <format>

namespace cheats_tools::times
{
    /**
     * The computer's local time now.
     */
    SavedTime timeNow()
    {
        const auto now = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &now);
        return { .year = local.tm_year + 1900, .month = local.tm_mon + 1, .day = local.tm_mday, .hour = local.tm_hour, .minute = local.tm_min, .second = local.tm_sec };
    }

    /**
     * A time as the mod's files keep it, `2026-11-28T09:41:05`, which sorts as the times do.
     */
    std::string savedText(const SavedTime& time)
    {
        return std::format("{:04}-{:02}-{:02}T{:02}:{:02}:{:02}", time.year, time.month, time.day, time.hour, time.minute, time.second);
    }

    /**
     * A time read back as the files keep it, `YYYY-MM-DDTHH:MM:SS` or without its seconds; none where it is not such a time.
     */
    std::optional<SavedTime> parseSaved(const std::string_view text)
    {
        const auto number = [text](const std::size_t at, const std::size_t digits) -> std::optional<int> {
            int value = 0;
            if (at + digits > text.size() || std::from_chars(text.data() + at, text.data() + at + digits, value).ptr != text.data() + at + digits) {
                return std::nullopt;
            }
            return value;
        };
        if (text.size() < 16 || text[4] != '-' || text[7] != '-' || (text[10] != 'T' && text[10] != ' ') || text[13] != ':') {
            return std::nullopt;
        }
        const auto year = number(0, 4);
        const auto month = number(5, 2);
        const auto day = number(8, 2);
        const auto hour = number(11, 2);
        const auto minute = number(14, 2);
        const auto second = text.size() >= 19 && text[16] == ':' ? number(17, 2) : std::optional(0);
        if (!year || !month || !day || !hour || !minute || !second || *month < 1 || *month > 12 || *day < 1 || *day > 31 || *hour > 23 || *minute > 59 || *second > 59) {
            return std::nullopt;
        }
        return SavedTime{ .year = *year, .month = *month, .day = *day, .hour = *hour, .minute = *minute, .second = *second };
    }

    /**
     * The time of day, "09:41".
     */
    std::string clockText(const SavedTime& time)
    {
        return std::format("{:02}:{:02}", time.hour, time.minute);
    }
}
