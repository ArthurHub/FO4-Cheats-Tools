#pragma once

#include <array>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>

#include "actions/Action.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::items
{
    /**
     * What Bulk adds asks of the game, which a test gives without one.
     */
    struct BulkAddsHost
    {
        // runs an action with its params as a press on its row does, a destructive one after the panel's confirmation,
        // and gives the row each of its results
        std::function<void(const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult)> run;
    };

    // the stops of the components' amount, of each
    inline constexpr std::array<int, 7> COMPONENT_STOPS{ 10, 25, 50, 100, 250, 500, 1000 };

    // the stops of the caps' amount
    inline constexpr std::array<int, 10> CAPS_STOPS{ 100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000, 100000 };

    // the stops of the ammo's amount, in magazines
    inline constexpr std::array<int, 6> MAGAZINE_STOPS{ 1, 2, 5, 10, 25, 50 };

    /**
     * Items » Bulk adds, as the design system's BulkAddsPage: many items in one action, by section. Crafting (every
     * component, an amount of each), caps and keys, magazines and bobbleheads, ammo for the weapons in hand or carried,
     * and Remove every item, which asks first. Each row runs its action through the host; the panel's search keeps the
     * rows whose names it finds.
     */
    class BulkAddsView : public ui::PageView
    {
    public:
        explicit BulkAddsView(BulkAddsHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;

    private:
        /**
         * A row of the page: its target key, name and help, its amount's stops (none for a plain button), and the action
         * it runs with the params for an amount; a plain button's text, Add where none, and its tone. A disabled row
         * says why in its help.
         */
        struct Row
        {
            std::string key;
            std::string label;
            std::string help;
            std::span<const int> stops;
            std::string actionId;
            std::function<actions::ParamValues(int amount)> params;
            std::string button;
            ui::controls::Tone tone = ui::controls::Tone::Normal;
            bool enabled = true;
        };

        bool matches(const std::string& label) const;
        void drawSection(const std::string& heading, std::span<const Row> rows, float width, std::optional<ui::PointedRow>& pointed);
        std::optional<ui::PointedRow> drawRow(const Row& row);

        BulkAddsHost _host;
        search::SearchQuery _query;

        // each row's amount, by its place among its stops, and its last result, by its key, kept for the session
        std::map<std::string, std::size_t> _stops;
        ui::RowResults _results{ ui::RowResults::Keeps::Each };
    };
}
