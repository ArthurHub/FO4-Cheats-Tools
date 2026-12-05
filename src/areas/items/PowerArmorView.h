#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "items/PowerArmorSets.h"
#include "search/Search.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::items
{
    /**
     * What Items » Power armor asks of the game, which a test gives without one.
     */
    struct PowerArmorHost
    {
        // the load order's power armor; null before the game's data is loaded
        std::function<const cheats_tools::items::PowerArmorSets*()> sets;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
    };

    /**
     * Items » Power armor, as the design system's PowerArmorPage: every power armor set of the load order in one Sets
     * section, in name order, which the panel's search narrows. Each is a row with its name, Place and the star; the
     * help line says what Place puts down and the plugins of the set's pieces.
     */
    class PowerArmorView : public ui::PageView
    {
    public:
        explicit PowerArmorView(PowerArmorHost host);

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _list.markStale();
        }

        // the ids of the sets the list shows, in its order, as it last took them
        [[nodiscard]] std::vector<std::string> shownSets() const;

    private:
        /**
         * A set as the page lists it: its family's id (the set Place takes), its family's name, its row's name, the
         * plugins of its pieces in load order, and its row's name folded for the search.
         */
        struct SetRow
        {
            std::string id;
            std::string family;
            std::string name;
            std::string plugins;
            search::FoldedName folded;
        };

        void refresh();
        std::optional<ui::PointedRow> drawSet(const SetRow& set);

        PowerArmorHost _host;

        // the load order's sets, read again as the page is shown; none before the game's data is loaded
        std::optional<std::vector<SetRow>> _sets;

        // the list's query, its one section and the places in _sets of the sets it shows, taken again as the query
        // changes or the page is shown
        ui::SectionedList _list;
        std::vector<std::size_t> _shown;

        // the last Place's set and result, its mark on the row until it is read
        std::optional<std::string> _resultSet;
        ui::RowResult _result;
    };
}
