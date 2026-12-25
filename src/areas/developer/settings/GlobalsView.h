#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "settings/GlobalIndex.h"
#include "ui/EditRow.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::developer::settings
{
    /**
     * What Developer » Globals asks of the game, which a test gives without one.
     */
    struct GlobalsHost
    {
        // the load order's globals; null before the game's data is loaded and while they are read
        std::function<const cheats_tools::settings::GlobalIndex*()> index;
        // a global's value now, and the one from before its first change in the session, none while it has that one
        std::function<float(const cheats_tools::settings::Global&)> value;
        std::function<std::optional<float>(const cheats_tools::settings::Global&)> start;
        // runs an action as a value's change (ToolPanel::runValue)
        ui::RowRunner run;
    };

    /**
     * Which globals the page lists by their values as it takes its rows: every one, those at 0 or 1, edited as
     * switches, those not at 0, or those changed in the session.
     */
    enum class GlobalsShown : std::uint8_t
    {
        All,
        Switches,
        NotZero,
        Changed
    };

    inline constexpr std::array<std::string_view, 4> GLOBALS_SHOWN_IDS{ "all", "switches", "notZero", "changed" };

    /**
     * Developer » Globals, as the design system's GlobalsPage: From and Show at the top of the list of the globals of
     * that plugin, scrolling with it, each a row with its value; the panel's search narrows it by editor ID or form ID.
     */
    class GlobalsView : public ui::PageView
    {
    public:
        explicit GlobalsView(GlobalsHost host)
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
        void setShown(GlobalsShown shown);

        // the places in the index of the globals listed, in the list's order, as it last took them
        [[nodiscard]] const std::vector<std::size_t>& listed() const
        {
            return _listed;
        }

    private:
        void refresh(const cheats_tools::settings::GlobalIndex& index);
        bool isShown(const cheats_tools::settings::Global& global, GlobalsShown shown) const;
        ui::FilterLead lead();
        std::optional<ui::PointedRow> drawGlobal(const cheats_tools::settings::GlobalIndex& index, std::size_t row);

        GlobalsHost _host;
        // the plugin listed, every one with none
        std::optional<std::size_t> _plugin;
        GlobalsShown _shown = GlobalsShown::All;

        // the From and Show lists' options, taken again with the rows
        std::vector<std::optional<std::size_t>> _sourceOptions;
        std::vector<std::string> _sourceNames;
        std::vector<std::string> _sourceCounts;
        std::vector<std::string> _shownNames;
        std::vector<std::string> _shownCounts;

        ui::FilteredList _browser{ { .filters = "globals.filters",
            .options = "",
            .section = "",
            .notReadYet = "globals.notReadYet",
            .nothingHere = "globals.nothingHere",
            .nothingMatches = "globals.nothingMatches",
            .matchesElsewhere = "globals.matchesElsewhere" } };
        std::vector<std::size_t> _listed;
        ui::TypedRow _typed;
        ui::RowResults _results;
    };
}
