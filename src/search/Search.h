#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/imgui/controls/TextSearch.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::search
{
    // what the player typed, a name folded once, and where its words match a name, as the framework's controls match
    // them: each word of the query starts a word of the name, case and accents ignored
    using FoldedName = f4cf::imgui::controls::FoldedName;
    using SearchQuery = f4cf::imgui::controls::SearchQuery;
    using TextRange = f4cf::imgui::controls::TextRange;
    using f4cf::imgui::controls::matches;
    using f4cf::imgui::controls::matchRanges;

    /**
     * The names the search matches, as the panel shows them: each area with its pages, each page with the rows it
     * shows, by their places among the page's rows.
     */
    struct SearchRow
    {
        std::size_t place = 0;
        std::string name;
    };

    struct SearchPage
    {
        std::string name;
        std::vector<SearchRow> rows;

        // how many entries of the page's view match the query, as the item browser's items
        std::size_t viewCount = 0;
    };

    struct SearchArea
    {
        std::string name;
        std::vector<SearchPage> pages;
    };

    /**
     * A page the search shows, by its place in its area, with the places of the rows it shows: the ones that match, or
     * every one for a page found by its name or its area's; and how many entries of its view match.
     */
    struct PageFound
    {
        std::size_t place = 0;
        std::vector<std::size_t> rows;
        bool byName = false;
        std::size_t viewCount = 0;

        [[nodiscard]] std::size_t count() const
        {
            return rows.size() + viewCount;
        }
    };

    /**
     * An area the search shows, by its place, with the pages it shows in their order.
     */
    struct AreaFound
    {
        std::size_t place = 0;
        std::vector<PageFound> pages;

        // how many rows it shows, of every page
        std::size_t count = 0;
    };

    /**
     * What a query found in the panel: the areas it shows, in their order, and how many rows of all of them.
     */
    struct PanelFound
    {
        std::vector<AreaFound> areas;
        std::size_t count = 0;

        [[nodiscard]] const AreaFound* area(std::size_t place) const;
        [[nodiscard]] const PageFound* page(std::size_t area, std::size_t page) const;
    };

    std::string identifierWords(std::string_view id);
    std::optional<std::uint32_t> formIdQuery(std::string_view text);
    std::vector<TextRange> matchIdentifierRanges(const SearchQuery& query, std::string_view id);
    PanelFound searchAreas(const std::vector<SearchArea>& areas, const SearchQuery& query);
}
