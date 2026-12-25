#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "search/Search.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::ui
{
    /**
     * How a list's sections are headed: a heading that folds, a heading that does not (a lone section's name), or none
     * (a lone section that the page's filter already names).
     */
    enum class Headings
    {
        Folding,
        Plain,
        None
    };

    /**
     * A section of a list as its view gives it: what its heading shows, how many rows it has, and for one of the view's
     * things which of them each row is.
     */
    struct ListSection
    {
        // the section's id, its fold's key and its heading's target, `section:<id>`
        std::string id;
        std::string name;
        // the count its heading shows: its rows, or with sections under it, theirs
        std::size_t count = 0;
        // how many rows of its own it has, under its heading
        std::size_t rows = 0;
        // how deep it sits: a section under another is one deeper and follows it, and folds with it
        int depth = 0;
        // the start of its heading's help line keys (`.help`, `.helpFolded`), where it is not the list's: a section of
        // something else than the list's things, which has no count
        std::string help = {};
        // the place of each row's thing in what the view lists, as an index of the load order
        std::vector<std::size_t> places = {};
    };

    /**
     * A line of a list's layout: a section's heading, or one of its rows, and its top from the list's top.
     */
    struct ListLine
    {
        std::size_t section = 0;
        // the row's place in its section; none for the section's heading
        std::optional<std::size_t> row;
        float y = 0.0f;
    };

    /**
     * The heights of a list's lines: a heading's, and a row's with the gap under it.
     */
    struct LineHeights
    {
        float heading = 0.0f;
        float row = 0.0f;
    };

    /**
     * The lines a list draws for a scroll position, and the list's whole height, which its scroll bar is of.
     */
    struct ListLayout
    {
        std::vector<ListLine> lines;
        float height = 0.0f;
    };

    // a row by its section's place and its place in it
    using ListRow = std::pair<std::size_t, std::size_t>;

    /**
     * A page's list of rows in sections, as the pages that list the load order's things have it: the panel's query, the
     * sections the view takes for it, and their folds, kept for the session, apart from those folded while a query is
     * typed, which start open so a search shows every section it finds rows in, and the kept folds come back as it is
     * cleared. Its layout is the lines in sight, so a list of thousands draws a screenful.
     */
    class SectionedList
    {
    public:
        /**
         * The panel's query, which the view takes its sections again for.
         */
        [[nodiscard]] const search::SearchQuery& query() const
        {
            return _query;
        }

        [[nodiscard]] const std::vector<ListSection>& sections() const
        {
            return _sections;
        }

        [[nodiscard]] Headings headings() const
        {
            return _headings;
        }

        /**
         * Whether the view must take its sections again: the query changed, or the view said so.
         */
        [[nodiscard]] bool stale() const
        {
            return _stale;
        }

        void markStale()
        {
            _stale = true;
        }

        void setQuery(search::SearchQuery query);
        void clear();
        void setSections(std::vector<ListSection> sections, Headings headings, bool toTop = true);
        void setPlaces(std::vector<ListSection> sections, Headings lone = Headings::Folding, bool toTop = true);
        [[nodiscard]] std::size_t place(std::size_t section, std::size_t row) const;
        [[nodiscard]] std::vector<std::size_t> places() const;
        [[nodiscard]] std::size_t listed() const;
        [[nodiscard]] bool takeScrollToTop();
        [[nodiscard]] bool folded(std::string_view id) const;
        void toggle(const std::string& id);
        [[nodiscard]] ListLayout layout(float top, float bottom, const LineHeights& heights, float lead = 0.0f, std::optional<ListRow> pinned = std::nullopt) const;

    private:
        [[nodiscard]] const std::set<std::string, std::less<>>& folds() const;

        search::SearchQuery _query;
        std::vector<ListSection> _sections;
        Headings _headings = Headings::Folding;
        bool _stale = true;
        bool _scrollToTop = false;

        // the folded sections by id, kept for the session; and those folded while the query is typed
        std::set<std::string, std::less<>> _folded;
        std::set<std::string, std::less<>> _searchFolded;
    };
}
