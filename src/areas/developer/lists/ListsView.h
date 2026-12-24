#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "lists/LeveledIndex.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::developer::lists
{
    /**
     * What Developer » Leveled lists asks of the game, which a test gives without one.
     */
    struct ListsHost
    {
        // the load order's leveled lists; null before the game's data is loaded and while they are read
        std::function<const cheats_tools::lists::LeveledIndex*()> index;
        // opens a list's page, a level down, by its form ID
        std::function<void(std::uint32_t formId)> open;
    };

    /**
     * Developer » Leveled lists, as the design system's LeveledListsPage: From and Type at the top of the list of the
     * leveled lists of that plugin and kind, scrolling with it, in folding sections by what they give (Items, NPCs); the
     * panel's search narrows the list by editor ID or form ID. Each row is a list's editor ID with Open.
     */
    class ListsView : public ui::PageView
    {
    public:
        explicit ListsView(ListsHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _browser.markStale();
        }

        void setSource(std::optional<std::size_t> plugin);
        void setKind(std::optional<cheats_tools::lists::ListKind> kind);

        // the sections' ids and their lists' places in the index, in the list's order, as it last took them
        [[nodiscard]] const std::vector<std::pair<std::string, std::vector<std::size_t>>>& sections() const
        {
            return _sections;
        }

    private:
        void refresh(const cheats_tools::lists::LeveledIndex& index);
        ui::FilterLead lead();
        std::optional<ui::PointedRow> drawList(const cheats_tools::lists::LeveledIndex& index, std::size_t place);

        ListsHost _host;
        // the plugin and the kind listed, every one with none
        std::optional<std::size_t> _plugin;
        std::optional<cheats_tools::lists::ListKind> _kind;

        // the From and Type lists' options (each what it chooses, its name and its count), taken again with the rows
        std::vector<std::optional<std::size_t>> _sourceOptions;
        std::vector<std::string> _sourceNames;
        std::vector<std::string> _sourceCounts;
        std::vector<std::optional<cheats_tools::lists::ListKind>> _kindOptions;
        std::vector<std::string> _kindNames;
        std::vector<std::string> _kindCounts;

        ui::FilteredList _browser{ { .filters = "lists.filters",
            .options = "",
            .section = "lists.section",
            .notReadYet = "lists.notReadYet",
            .nothingHere = "lists.nothingHere",
            .nothingMatches = "lists.nothingMatches",
            .matchesElsewhere = "lists.matchesElsewhere" } };
        std::vector<std::pair<std::string, std::vector<std::size_t>>> _sections;
        std::size_t _listed = 0;
    };
}
