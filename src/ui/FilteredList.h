#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "HelpLine.h"
#include "SectionedList.h"
#include "search/Search.h"

namespace cheats_tools::ui
{
    /**
     * A choice above a filtered list, as From or Type: a dropdown of its options, each with how many rows it has.
     */
    struct FilterChoice
    {
        // the key of its text, and of its target
        const char* key = "";
        // the options the list shows, and the place among them of the one chosen
        std::vector<std::string_view> names;
        std::size_t chosen = 0;
        // how many rows each option has, and a short lead before each (a plugin's load-order index); none where empty
        std::vector<std::string_view> counts;
        std::vector<std::string_view> leads;
        // the option a rule is drawn after, as the first that stands for all
        std::optional<std::size_t> ruleAfter;
        // what the help line tells of the row, and of an option in the open list: its name where none is given
        std::string help;
        std::function<std::string(std::size_t option)> optionHelp;
        // an option was picked, by its place; the list takes its rows again after it
        std::function<void(std::size_t option)> pick;
    };

    /**
     * A choice's options as a view keeps them by place (a source's or a type's place in its index): the places the
     * list shows, and each place's name, count and lead; and the place a rule is drawn after.
     */
    struct PlacedOptions
    {
        std::span<const std::size_t> places;
        std::span<const std::string> names;
        std::span<const std::string> counts;
        std::span<const std::string> leads;
        std::optional<std::size_t> ruleAfter;
    };

    FilterChoice placedChoice(const char* key, std::size_t chosen, const PlacedOptions& options, std::string help, std::function<void(std::size_t place)> pick);

    /**
     * A switch under a filtered list's Options. Its help's key is its text's with `.help`.
     */
    struct FilterSwitch
    {
        const char* key = "";
        bool on = false;
        // the switch was flipped; the list takes its rows again after it
        std::function<void(bool on)> set;
    };

    /**
     * What stands above a filtered list's rows, as its view gives it for a frame: the heading, the choices, a row of the
     * view's own under them, and the switches of Options.
     */
    struct FilterLead
    {
        // what the filters choose, "Fallout4.esm · Weapons", and how many rows the list holds
        std::string heading;
        std::size_t listed = 0;
        std::vector<FilterChoice> choices;
        // the view's own rows under the choices (Each of the n listed, Spawn as), each drawn at the place given
        std::vector<std::function<std::optional<PointedRow>(const ImVec2& pos)>> ownRows;
        // the switches under the folding Options heading; none leaves the heading out
        std::vector<FilterSwitch> options;
    };

    /**
     * What a view gives its filtered list for a frame.
     */
    struct FilteredFrame
    {
        // the pane's ImGui id
        const char* id = "ListRows";
        // what the rows are taken from, and its revision: null before it is read, and another one takes the rows again
        const void* index = nullptr;
        std::uint32_t revision = 0;
        // takes the rows again for the filters and the list's query, and sets the list's sections
        std::function<void()> refresh;
        // how many rows the list's query finds with every filter at All
        std::function<std::size_t()> countEverywhere;
        // what stands above the rows, asked once the rows are taken
        std::function<FilterLead()> lead;
        // the row drawn wherever it is, asked once the rows are taken; none where not given
        std::function<std::optional<ListRow>()> pinned;
        // draws a section's row at the cursor, in the width given
        std::function<std::optional<PointedRow>(std::size_t section, std::size_t row, float width)> drawRow;
        // the key of what an empty list says in place of the view's own text, as what the player is to choose first
        std::string_view nothingHere;
    };

    /**
     * The keys of a filtered list's texts, each written whole by its view: the filters' and the Options' headings
     * (their helps `.help` and `.helpFolded` under them, and each its target's key), the start of a section heading's
     * help keys, and the muted lines of a list not read yet, with nothing in it, with nothing the search finds, and
     * with matches under other filters (a plural of their count).
     */
    struct FilteredKeys
    {
        std::string_view filters;
        std::string_view options;
        std::string_view section;
        std::string_view notReadYet;
        std::string_view nothingHere;
        std::string_view nothingMatches;
        std::string_view matchesElsewhere;
    };

    /**
     * A list of the load order's things under its filters, as the item browser, Spawn, Quests and Map markers have it,
     * in one scrolling pane: the filters' folding heading and, while it is open, the choices, a row of the view's own
     * and the folded Options, a rule under them; then the rows in their sections (SectionedList). It takes the rows
     * again as a filter, the query or the index changes, and says where the search found rows while the filters chosen
     * hide them all.
     */
    class FilteredList
    {
    public:
        explicit FilteredList(const FilteredKeys& keys)
            : _keys(keys)
        {}

        [[nodiscard]] SectionedList& list()
        {
            return _list;
        }

        [[nodiscard]] const SectionedList& list() const
        {
            return _list;
        }

        [[nodiscard]] const search::SearchQuery& query() const
        {
            return _list.query();
        }

        void markStale()
        {
            _list.markStale();
        }

        // how many rows the search finds with every filter at All, while the filters chosen find none; 0 otherwise
        [[nodiscard]] std::size_t matchesElsewhere() const
        {
            return _matchesElsewhere;
        }

        [[nodiscard]] bool filtersFolded() const
        {
            return _filtersFolded;
        }

        [[nodiscard]] bool optionsFolded() const
        {
            return _optionsFolded;
        }

        [[nodiscard]] bool takesRowsAgain(const FilteredFrame& frame) const;
        std::size_t search(const search::SearchQuery& query, const std::function<std::size_t()>& countEverywhere);
        std::optional<PointedRow> draw(float width, float height, const FilteredFrame& frame);

    private:
        void refresh(const FilteredFrame& frame);
        std::optional<PointedRow> drawLead(const FilterLead& lead, float ruleTop);
        std::optional<PointedRow> drawHeading(const FilterLead& lead, const ImVec2& pos, float width);
        std::optional<PointedRow> drawChoice(const FilterChoice& choice, const ImVec2& pos);
        std::optional<PointedRow> drawOptions(const FilterLead& lead, const ImVec2& pos, float width, float rowStep);

        FilteredKeys _keys;
        // the list's query, sections and folds
        SectionedList _list;
        // what the rows were last taken from
        const void* _shownIndex = nullptr;
        std::uint32_t _shownRevision = 0;
        std::size_t _matchesElsewhere = 0;
        // whether the filters and the options are folded, kept for the session
        bool _filtersFolded = false;
        bool _optionsFolded = true;
    };
}
