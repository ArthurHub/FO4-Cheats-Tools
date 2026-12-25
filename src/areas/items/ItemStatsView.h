#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ModStack.h"
#include "StackChoice.h"
#include "actions/Action.h"
#include "items/ItemEdits.h"
#include "ui/EditRow.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::items
{
    /**
     * What Items » Stats asks of the game, which a test gives without one.
     */
    struct ItemStatsHost
    {
        // the player's weapon and armor stacks, and their names, as the choice of the item has them
        std::function<std::vector<ModStack>()> stacks;
        std::function<std::string(const std::string& name)> itemName;
        // a stack's stats now, by its item's form ID and its place; none where the player carries it no more
        std::function<std::optional<cheats_tools::items::ItemSheet>(std::uint32_t formId, int stack)> sheet;
        // runs an action as a value's change (ToolPanel::runValue)
        ui::RowRunner run;
    };

    /**
     * Items » Stats, as the design system's ItemStatsPage: the item at the top, under a folding heading that names it,
     * the held weapon at first; then its stats in sections, each a value row over what the game has now, changed in it at
     * once. A changed one is amber, the value from before in its tag, with Reset. The page reads the stats each frame.
     */
    class ItemStatsView : public ui::PageView
    {
    public:
        explicit ItemStatsView(ItemStatsHost host)
            : _host(std::move(host)),
              _choice({ .stacks = _host.stacks, .itemName = _host.itemName })
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _browser.markStale();
        }

        void forget();
        void pick(std::size_t option);

        [[nodiscard]] const StackChoice& choice() const
        {
            return _choice;
        }

    private:
        /**
         * A row of the page: a stat by its place in the sheet, or a text of the item, as its ammo, by its key.
         */
        struct Row
        {
            std::string key;
            std::string name;
            std::optional<std::size_t> stat;
        };

        struct Section
        {
            std::string id;
            std::vector<Row> rows;
        };

        void readSheet();
        [[nodiscard]] std::vector<Section> rowsOf(const cheats_tools::items::ItemSheet& sheet, const search::SearchQuery& query) const;
        void refresh();
        ui::FilterLead lead();
        std::optional<ui::PointedRow> drawRow(const Row& row, ui::ListRow place);
        std::optional<ui::PointedRow> drawText(const Row& row);
        std::optional<ui::PointedRow> drawStat(const Row& row, ui::ListRow place);
        [[nodiscard]] std::string statHelp(const cheats_tools::items::StatRow& stat) const;

        ItemStatsHost _host;
        StackChoice _choice;

        // the stats of the item shown, read each frame; the empty sheet for none
        cheats_tools::items::ItemSheet _sheet;
        std::vector<Section> _sections;
        std::size_t _listed = 0;

        // the item the sections were last taken for, and whether they start at the list's top when next taken
        std::optional<std::pair<std::uint32_t, std::uint32_t>> _sectionsFor;
        bool _toTop = true;

        ui::FilteredList _browser{ { .filters = "statsPage.filters",
            .options = "statsPage.filters",
            .section = "statsPage.section",
            .notReadYet = "statsPage.nothingHere",
            .nothingHere = "statsPage.nothingHere",
            .nothingMatches = "statsPage.nothingMatches",
            .matchesElsewhere = "statsPage.nothingMatches" } };
        ui::TypedRow _typed;
        ui::RowResults _results;
    };
}
