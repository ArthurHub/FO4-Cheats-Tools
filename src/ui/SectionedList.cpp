#include "SectionedList.h"

#include <algorithm>
#include <numeric>

namespace cheats_tools::ui
{
    /**
     * Keeps the panel's query: the list is taken again for it, and the sections folded while it is typed start open.
     */
    void SectionedList::setQuery(search::SearchQuery query)
    {
        _query = std::move(query);
        _searchFolded.clear();
        _stale = true;
    }

    /**
     * Nothing to list, as before the game's data is loaded: no section, and stale, so the view takes the list once it
     * has one.
     */
    void SectionedList::clear()
    {
        _sections.clear();
        _stale = true;
    }

    /**
     * The sections the view took for the query, in the order they are drawn, each under the one before it where it is
     * deeper. A list taken again starts at its top, unless `toTop` is false, as for the same item changed.
     */
    void SectionedList::setSections(std::vector<ListSection> sections, const Headings headings, const bool toTop)
    {
        _sections = std::move(sections);
        _headings = headings;
        _stale = false;
        _scrollToTop = _scrollToTop || toTop;
    }

    /**
     * As setSections, for sections given by the places of their rows' things: each section's rows and count are its
     * places, and one with nothing to list is left out, so a list that finds nothing has none and says so. A section of
     * something else gives its `rows` itself. Several sections fold; `lone` is how one by itself is headed.
     */
    void SectionedList::setPlaces(std::vector<ListSection> sections, const Headings lone, const bool toTop)
    {
        for (auto& section : sections) {
            if (!section.places.empty()) {
                section.count = section.rows = section.places.size();
            }
        }
        std::erase_if(sections, [](const ListSection& section) {
            return section.rows == 0;
        });
        const auto headings = sections.size() > 1 ? Headings::Folding : lone;
        setSections(std::move(sections), headings, toTop);
    }

    /**
     * The place of a row's thing, in a section given by places.
     */
    std::size_t SectionedList::place(const std::size_t section, const std::size_t row) const
    {
        return _sections[section].places[row];
    }

    /**
     * The places of all the things listed, in the list's order, folded sections too.
     */
    std::vector<std::size_t> SectionedList::places() const
    {
        std::vector<std::size_t> all;
        for (const auto& section : _sections) {
            all.insert(all.end(), section.places.begin(), section.places.end());
        }
        return all;
    }

    /**
     * How many things the list has, in every section, folded ones too.
     */
    std::size_t SectionedList::listed() const
    {
        return std::accumulate(_sections.begin(), _sections.end(), std::size_t{ 0 }, [](const std::size_t sum, const ListSection& section) {
            return sum + section.places.size();
        });
    }

    /**
     * Whether the list must scroll to its top, once after it is taken again.
     */
    bool SectionedList::takeScrollToTop()
    {
        return std::exchange(_scrollToTop, false);
    }

    /**
     * The folds in use: those kept, or while there is a query, those made since it was typed.
     */
    const std::set<std::string, std::less<>>& SectionedList::folds() const
    {
        return _query.empty() ? _folded : _searchFolded;
    }

    /**
     * Whether a section is folded; never with headings that do not fold.
     */
    bool SectionedList::folded(const std::string_view id) const
    {
        return _headings == Headings::Folding && folds().contains(id);
    }

    /**
     * Folds a section or opens it, in the folds in use; nothing with headings that do not fold.
     */
    void SectionedList::toggle(const std::string& id)
    {
        if (_headings != Headings::Folding) {
            return;
        }
        auto& folds = _query.empty() ? _folded : _searchFolded;
        if (!folds.erase(id)) {
            folds.insert(id);
        }
    }

    /**
     * The lines to draw for the part of the list in sight, from `top` to `bottom` (from the list's top), after a block
     * `lead` tall: each section's heading where it has one, then its rows, a folded section's rows and the sections
     * under it left out. A line is in sight while any of it is; the pinned row is drawn wherever it is, as a text
     * input needs to be drawn each frame.
     */
    ListLayout SectionedList::layout(const float top, const float bottom, const LineHeights& heights, const float lead, const std::optional<ListRow> pinned) const
    {
        ListLayout layout;
        const auto inSight = [&](const float y, const float height) {
            return y + height >= top && y <= bottom;
        };
        float y = lead;
        // the depth of the folded section whose sections under it are left out
        std::optional<int> foldedAt;
        for (std::size_t place = 0; place < _sections.size(); ++place) {
            const auto& section = _sections[place];
            if (foldedAt && section.depth > *foldedAt) {
                continue;
            }
            foldedAt.reset();
            if (_headings != Headings::None) {
                if (inSight(y, heights.heading)) {
                    layout.lines.push_back({ .section = place, .y = y });
                }
                y += heights.heading;
            }
            if (folded(section.id)) {
                foldedAt = section.depth;
                continue;
            }
            for (std::size_t row = 0; row < section.rows; ++row) {
                if (inSight(y, heights.row) || pinned == ListRow{ place, row }) {
                    layout.lines.push_back({ .section = place, .row = row, .y = y });
                }
                y += heights.row;
            }
        }
        layout.height = y;
        return layout;
    }
}
