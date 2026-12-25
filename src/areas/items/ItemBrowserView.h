#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "actions/Action.h"
#include "items/ItemIndex.h"
#include "items/ItemParts.h"
#include "items/ItemStats.h"
#include "ui/ActionRows.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::items
{
    /**
     * An option of the browser's Options, which the config's [Items] holds too.
     */
    enum class BrowserOption : std::uint8_t
    {
        ObtainableOnly,
        CollapseSameNames,
        PluginsByName,
    };

    /**
     * What the item browser asks of the game, which a test gives without one.
     */
    struct ItemBrowserHost
    {
        // the load order's items, read on the first call; null before the game's data is loaded
        std::function<const cheats_tools::items::ItemIndex*()> index;
        // how many of an item, by its form ID, the player has
        std::function<int(std::uint32_t formId)> inventoryCount;
        // what the help line says of an item, from its record, by its form ID; none for a form the game lacks
        std::function<std::optional<cheats_tools::items::ItemStats>(std::uint32_t formId)> stats;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
        // sets an option for the session, over the config's and never saved; the index lists by it from its next ask
        std::function<void(BrowserOption option, bool on)> setOption;
    };

    // the stops of an item's amount slider
    inline constexpr std::array<int, 10> AMOUNT_STOPS{ 1, 2, 5, 10, 25, 50, 100, 250, 500, 1000 };

    // the stops of Each of the n listed's amount slider
    inline constexpr std::array<int, 7> EACH_STOPS{ 1, 2, 5, 10, 25, 50, 100 };

    /**
     * Items » Browser, as the design system's ItemBrowser: From, Type, Add to, Each of the n listed and the folded Options
     * at the top of the list of the items of that source and type, scrolling with it; the panel's search narrows the list. Each row is an item with its amount control
     * (ui::drawActionRow), a slider over round stops and its Add button; a long press on Add types an exact amount on
     * the framework's keyboard. Each of the n listed adds an amount of every item the list shows.
     */
    class ItemBrowserView : public ui::PageView
    {
    public:
        explicit ItemBrowserView(ItemBrowserHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _browser.markStale();
        }

        void setSource(std::size_t source);
        void setFilter(std::size_t filter);
        void setSlot(std::size_t slot);

        [[nodiscard]] std::size_t source() const
        {
            return _source;
        }

        [[nodiscard]] std::size_t filter() const
        {
            return _filter;
        }

        // the Slot list's choice: 0 for All slots, else 1 and the slot's bit (1 for slot 30)
        [[nodiscard]] std::size_t slot() const
        {
            return _slot;
        }

        // the places of the items the list shows, as it last drew them
        // how many entries the search finds with every filter at All, while the filters chosen find none; 0 otherwise
        [[nodiscard]] std::size_t matchesElsewhere() const
        {
            return _browser.matchesElsewhere();
        }

        [[nodiscard]] const std::vector<std::size_t>& shownItems() const
        {
            return _shown;
        }

    private:
        /**
         * A section of the list, which folds where the list has more than one, two levels at most, one below the Type
         * list's choice: by type with Type All, each by group; by group with a type chosen (Other for the items in none),
         * each by subgroup; by subgroup with a group chosen. A section with sections under it has no items of its own,
         * and counts theirs; its key starts theirs, `<its key>/<id>`. An item in two groups is in both.
         */
        struct Section
        {
            std::string key;
            std::string name;
            std::vector<std::size_t> items;
            std::size_t count = 0;
            int depth = 0;
        };

        void refresh(const cheats_tools::items::ItemIndex& index);
        void listSlots(const cheats_tools::items::ItemIndex& index);
        [[nodiscard]] bool armorChosen(const cheats_tools::items::ItemIndex& index) const;
        [[nodiscard]] std::optional<std::size_t> slotBit() const;
        void buildSections(const cheats_tools::items::ItemIndex& index);
        void addSection(int depth, std::string key, std::string name, std::vector<std::size_t> items);
        void addSplit(const cheats_tools::items::ItemIndex& index, std::string key, std::string name, std::vector<std::size_t> items,
            std::optional<cheats_tools::items::PartScheme> scheme);
        ui::FilterLead lead(const cheats_tools::items::ItemIndex& index);
        std::optional<ui::PointedRow> drawAddTo(const ImVec2& pos);
        std::optional<ui::PointedRow> drawEach(const cheats_tools::items::ItemIndex& index, const ImVec2& pos);
        std::optional<ui::PointedRow> drawItem(const cheats_tools::items::ItemIndex& index, std::size_t section, std::size_t item);
        void add(const cheats_tools::items::ItemIndex& index, std::size_t item, int count);

        ItemBrowserHost _host;
        std::size_t _source = 0;
        std::size_t _filter = 0;
        std::size_t _slot = 0;
        // Add to's choice: the player's inventory, or what they point at once an Add is pressed
        bool _toPointed = false;

        // the items of the source and the type that match the query, in name order, and the From and Type lists' texts,
        // taken again as one of those or the index changes
        std::vector<std::size_t> _shown;
        std::vector<std::string> _sourceNames;
        std::vector<std::string> _sourceCounts;
        std::vector<std::string> _sourceLeads;
        std::vector<std::size_t> _sourcePlaces;
        std::vector<std::string> _filterNames;
        std::vector<std::string> _filterCounts;
        std::vector<std::string> _filterLeads;
        // the places of the types and groups the Type list shows: those the source has items of, and the chosen one
        std::vector<std::size_t> _filterPlaces;
        // the Slot list's texts, All slots then each slot, and the places it shows: those with items, and the chosen one
        std::vector<std::string> _slotNames;
        std::vector<std::string> _slotCounts;
        std::vector<std::string> _slotLeads;
        std::vector<std::size_t> _slotPlaces;

        // each row's amount, by its place among the stops, kept for the session; a row not moved is at the first
        std::map<std::size_t, std::size_t> _amounts;

        // the list under its filters: its query, sections and folds; and its sections' items
        ui::FilteredList _browser{ { .filters = "items.filters",
            .options = "items.options",
            .section = "items.section",
            .notReadYet = "items.notReadYet",
            .nothingHere = "items.nothingHere",
            .nothingMatches = "items.nothingMatches",
            .matchesElsewhere = "items.matchesElsewhere" } };
        std::vector<Section> _sections;

        // the row whose exact amount is typed, by its section and item, drawn wherever it is
        std::optional<std::size_t> _typedSection;
        std::optional<std::size_t> _typedItem;

        // Each of the n listed's amount, by its place among its stops, and its last result, with its mark until read
        std::size_t _eachStop = 0;
        ui::RowResults _eachResults;

        // the last Add's row and result, its mark on the row until it is read
        ui::RowResults _results;
    };
}
