#include "TimeTexts.h"

#include <format>

#include "core/common/Texts.h"

namespace cheats_tools::times
{
    /**
     * A date in the player's language, "6 December", with its year where that is not today's.
     */
    std::string dateText(const SavedTime& time, const SavedTime& today)
    {
        const auto month = common::text(std::format("bookmarks.month.{}", time.month));
        return time.year == today.year ? common::formatText("bookmarks.date", time.day, month) : common::formatText("bookmarks.dateYear", time.day, month, time.year);
    }

    /**
     * A date short, "6 Dec".
     */
    std::string shortDateText(const SavedTime& time)
    {
        return common::formatText("bookmarks.dateShort", time.day, common::text(std::format("bookmarks.monthShort.{}", time.month)));
    }
}
