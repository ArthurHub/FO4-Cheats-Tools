#include "Bookmarks.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <numeric>

#include "search/Search.h"

namespace cheats_tools::navigation
{
    /**
     * A bookmark's name as typed: without control characters and the spaces at its ends, cut at
     * BOOKMARK_NAME_MAX_LENGTH UTF-8 characters. Empty when nothing is left.
     */
    std::string cleanBookmarkName(const std::string_view name)
    {
        std::string clean;
        clean.reserve(name.size());
        std::size_t characters = 0;
        for (const char c : name) {
            const auto byte = static_cast<unsigned char>(c);
            if (byte < 0x20 || byte == 0x7F) {
                continue;
            }
            // a byte that is not a UTF-8 continuation starts a character
            if ((byte & 0xC0) != 0x80 && ++characters > BOOKMARK_NAME_MAX_LENGTH) {
                break;
            }
            clean.push_back(c);
        }
        const auto first = clean.find_first_not_of(' ');
        if (first == std::string::npos) {
            return {};
        }
        return clean.substr(first, clean.find_last_not_of(' ') - first + 1);
    }

    /**
     * Whether two names are one bookmark's, as the search folds them: case and accents ignored, and each separator a
     * space.
     */
    bool sameBookmarkName(const std::string_view a, const std::string_view b)
    {
        return search::FoldedName(a) == search::FoldedName(b);
    }

    /**
     * The place of the bookmark of a name among the bookmarks, as sameBookmarkName compares names.
     */
    std::optional<std::size_t> findBookmark(const std::vector<Bookmark>& bookmarks, const std::string_view name)
    {
        const auto found = std::ranges::find_if(bookmarks, [name](const Bookmark& bookmark) {
            return sameBookmarkName(bookmark.name, name);
        });
        return found == bookmarks.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - bookmarks.begin()));
    }

    /**
     * A name no bookmark has: the name itself where it is free, else the name with " 2", " 3" and on, the first free.
     */
    std::string uniqueBookmarkName(const std::vector<Bookmark>& bookmarks, const std::string_view name)
    {
        std::string unique(name);
        for (int number = 2; findBookmark(bookmarks, unique); ++number) {
            unique = std::format("{} {}", name, number);
        }
        return unique;
    }

    /**
     * The name of a bookmark saved with none: its place, the computer's date as the strings shorten it, and its time,
     * "Corvega Assembly Plant - 28 Nov 09:41", so the same place another day has a name of its own.
     */
    std::string placeTimeName(const std::string_view place, const std::string_view date, const int hour, const int minute)
    {
        return std::format("{} - {} {:02}:{:02}", place, date, hour, minute);
    }

    /**
     * The places of the bookmarks, the newest first by when they were saved; those saved at once keep the file's order.
     */
    std::vector<std::size_t> newestFirst(const std::vector<Bookmark>& bookmarks)
    {
        std::vector<std::size_t> places(bookmarks.size());
        std::iota(places.begin(), places.end(), std::size_t{ 0 });
        std::ranges::stable_sort(places, [&bookmarks](const std::size_t a, const std::size_t b) {
            return bookmarks[a].saved > bookmarks[b].saved;
        });
        return places;
    }

    /**
     * The point of the compass nearest a heading in degrees from the north, clockwise: one of COMPASS_POINTS.
     */
    std::string_view compassPoint(const float heading)
    {
        const auto turned = std::fmod(std::fmod(heading, 360.0f) + 360.0f, 360.0f);
        const auto point = static_cast<std::size_t>(std::lround(turned / 45.0f)) % COMPASS_POINTS.size();
        return COMPASS_POINTS[point];
    }
}
