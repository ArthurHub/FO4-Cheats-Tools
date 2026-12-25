#include "Search.h"

#include <algorithm>
#include <array>
#include <optional>
#include <span>

// What the panel's search shows, on the framework's matcher (controls::TextSearch): a page's rows that match, with
// their area's and page's names as context, and a page or an area found by its name with all of it.

namespace
{
    using namespace cheats_tools::search;

    /**
     * Searches the rows of a page, with its area's and its own name as their context: the rows that match, and the
     * entries of its view that match, or with none of them, every row of a page whose name matches. None for a page that
     * shows nothing.
     */
    std::optional<PageFound> searchPage(const SearchPage& page, const std::size_t place, const SearchQuery& query, const FoldedName& areaName, const bool all)
    {
        const FoldedName name(page.name);
        PageFound found{ .place = place, .viewCount = page.viewCount };
        if (!all) {
            const std::array context{ areaName, name };
            for (const auto& row : page.rows) {
                if (matches(query, FoldedName(row.name), context)) {
                    found.rows.push_back(row.place);
                }
            }
        }
        if (found.rows.empty() && found.viewCount == 0 && (all || matches(query, name, std::span(&areaName, 1)))) {
            found.byName = true;
            for (const auto& row : page.rows) {
                found.rows.push_back(row.place);
            }
        }
        if (found.rows.empty() && found.viewCount == 0 && !found.byName) {
            return std::nullopt;
        }
        return found;
    }

    /**
     * Searches the pages of an area: the pages that show something, or with none of them, every page of an area whose
     * name matches. None for an area that shows nothing.
     */
    std::optional<AreaFound> searchArea(const SearchArea& area, const std::size_t place, const SearchQuery& query)
    {
        const FoldedName name(area.name);
        AreaFound found{ .place = place };
        for (const bool all : { false, true }) {
            if (all && (!found.pages.empty() || !matches(query, name))) {
                break;
            }
            for (std::size_t pagePlace = 0; pagePlace < area.pages.size(); ++pagePlace) {
                if (auto page = searchPage(area.pages[pagePlace], pagePlace, query, name, all)) {
                    found.count += page->count();
                    found.pages.push_back(std::move(*page));
                }
            }
        }
        if (found.pages.empty()) {
            return std::nullopt;
        }
        return found;
    }
}

namespace cheats_tools::search
{
    /**
     * An editor ID as words, for the search, which matches the start of a word: a space before an upper-case letter after
     * a lower-case one, before the last of a run of upper-case letters that a lower-case one follows, and between a
     * letter and a digit. "DebugRange" is "Debug Range", "QASmoke" "QA Smoke", "zUnusedCellar02" "z Unused Cellar 02".
     * ASCII, as editor IDs are.
     */
    std::string identifierWords(const std::string_view id)
    {
        const auto isUpper = [](const char c) {
            return c >= 'A' && c <= 'Z';
        };
        const auto isLower = [](const char c) {
            return c >= 'a' && c <= 'z';
        };
        const auto isDigit = [](const char c) {
            return c >= '0' && c <= '9';
        };
        std::string words;
        for (std::size_t at = 0; at < id.size(); ++at) {
            const char c = id[at];
            if (at > 0) {
                const char before = id[at - 1];
                const bool next = at + 1 < id.size() && isLower(id[at + 1]);
                const bool upperStarts = isUpper(c) && (isLower(before) || isDigit(before) || (isUpper(before) && next));
                const bool digitStarts = isDigit(c) && (isUpper(before) || isLower(before));
                const bool letterAfterDigit = (isUpper(c) || isLower(c)) && isDigit(before);
                if (upperStarts || digitStarts || letterAfterDigit) {
                    words += ' ';
                }
            }
            words += c;
        }
        return words;
    }

    /**
     * An identifier (an editor ID, a setting's name) folded once for the search: its words, then the whole of it, so a
     * query typed as either, or as both, finds it.
     */
    FoldedName foldedIdentifier(const std::string_view id)
    {
        return FoldedName(identifierWords(id).append(" ").append(id));
    }

    /**
     * A query as a form ID, as the console takes one: the whole text, spaces around it aside, four to eight hex digits,
     * case ignored, its leading zeros written or not ("1ED2F" and "0001ED2F" are one form ID). None for any other text,
     * whose words match names only.
     */
    std::optional<std::uint32_t> formIdQuery(std::string_view text)
    {
        const auto first = text.find_first_not_of(' ');
        if (first == std::string_view::npos) {
            return std::nullopt;
        }
        text = text.substr(first, text.find_last_not_of(' ') - first + 1);
        if (text.size() < 4 || text.size() > 8) {
            return std::nullopt;
        }
        std::uint32_t value = 0;
        for (const char c : text) {
            std::uint32_t digit = 0;
            if (c >= '0' && c <= '9') {
                digit = static_cast<std::uint32_t>(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                digit = static_cast<std::uint32_t>(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                digit = static_cast<std::uint32_t>(c - 'A' + 10);
            } else {
                return std::nullopt;
            }
            value = value << 4 | digit;
        }
        return value;
    }

    /**
     * Where a query matched an editor ID by its words (identifierWords), as ranges of the editor ID's own bytes, which
     * the panel underlines in the editor ID it shows.
     */
    std::vector<TextRange> matchIdentifierRanges(const SearchQuery& query, const std::string_view id)
    {
        const auto words = identifierWords(id);
        // each byte of the words at its byte of the editor ID; a space put in at the byte after it
        std::vector<std::size_t> origin;
        std::size_t at = 0;
        for (const char c : words) {
            origin.push_back(at);
            if (at < id.size() && c == id[at]) {
                ++at;
            }
        }
        origin.push_back(id.size());
        auto ranges = matchRanges(query, words);
        for (auto& range : ranges) {
            range = { .begin = origin[range.begin], .end = origin[range.end] };
        }
        return ranges;
    }

    /**
     * What a query finds in the panel's areas: in each, the rows that match, with the names of their area and page as
     * context, the pages they are on, and a page or an area found by its name with all of it. Nothing for an empty query.
     */
    PanelFound searchAreas(const std::vector<SearchArea>& areas, const SearchQuery& query)
    {
        PanelFound found;
        if (query.empty()) {
            return found;
        }
        for (std::size_t place = 0; place < areas.size(); ++place) {
            if (auto area = searchArea(areas[place], place, query)) {
                found.count += area->count;
                found.areas.push_back(std::move(*area));
            }
        }
        return found;
    }

    /**
     * The area the search shows at a place of the panel's areas, or null for one it does not show.
     */
    const AreaFound* PanelFound::area(const std::size_t place) const
    {
        const auto it = std::ranges::find(areas, place, &AreaFound::place);
        return it != areas.end() ? &*it : nullptr;
    }

    /**
     * The page the search shows at a place of an area, or null for one it does not show.
     */
    const PageFound* PanelFound::page(const std::size_t areaPlace, const std::size_t pagePlace) const
    {
        const auto found = area(areaPlace);
        if (!found) {
            return nullptr;
        }
        const auto it = std::ranges::find(found->pages, pagePlace, &PageFound::place);
        return it != found->pages.end() ? &*it : nullptr;
    }
}
