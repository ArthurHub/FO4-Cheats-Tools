#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "ItemKits.h"
#include "search/Search.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/SectionedList.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::items
{
    /**
     * What Items » Kits asks of the game, which a test gives without one.
     */
    struct KitsHost
    {
        // the kits of the kits file, read again at each call
        std::function<KitsRead()> kits;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
    };

    /**
     * Items » Kits, as the design system's KitsPage: the kits of the kits file in its order, by the sections it names
     * (a kit with none in Kits), under a folding heading each where there is more than one, which the panel's search
     * narrows. Each is a row with its name, Add and the star; the help line says how many items it adds.
     */
    class KitsView : public ui::PageView
    {
    public:
        explicit KitsView(KitsHost host);

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _list.markStale();
        }

        // the names of the kits the list shows, in its order, as it last took them
        [[nodiscard]] std::vector<std::string> shownKits() const;

        // a kit's row key, its target
        static std::string rowKey(const std::string& name);

    private:
        /**
         * A section of the list: its name, and the places in the read's kits of those it shows.
         */
        struct Section
        {
            std::string name;
            std::vector<std::size_t> kits;
        };

        const KitsRead& kits();
        void refresh();
        std::optional<ui::PointedRow> drawKit(const ItemKit& kit);

        KitsHost _host;

        // the kits, read as the page is first drawn and again as it is shown, each name folded for the search
        std::optional<KitsRead> _kits;
        std::vector<search::FoldedName> _folded;

        // the list's query, sections and folds; and the kits it shows by section, taken again as the query changes or
        // the page is shown
        ui::SectionedList _list;
        std::vector<Section> _sections;

        // the last Add's kit and result, its mark on the row until it is read
        std::optional<std::string> _resultKit;
        ui::RowResult _result;
    };
}
