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

#include "settings/ValueIndex.h"
#include "ui/EditRow.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"

namespace cheats_tools::areas
{
    /**
     * Which values a page lists by what they are at as it takes its rows: every one, those at 0 or 1, edited as switches,
     * those not at 0, those something adds to or takes from (an actor value's modifiers), or those changed in the session.
     */
    enum class ValuesShown : std::uint8_t
    {
        All,
        Switches,
        NotZero,
        Modified,
        Changed
    };

    inline constexpr std::array<std::string_view, 5> VALUES_SHOWN_IDS{ "all", "switches", "notZero", "modified", "changed" };

    /**
     * What a page of values is of: the prefix of its texts ("globals": globals.from, globals.show.all), the keys of its
     * list, the choices of its Show, and the actions of its rows, with the parameter each takes the value's form by.
     */
    struct ValuesPage
    {
        std::string texts;
        ui::FilteredKeys keys;
        const char* listId = "";
        const char* fromKey = "";
        const char* showKey = "";
        // From's choice of every plugin, and the heading's words for every value
        const char* allPlugins = "";
        const char* allValues = "";
        std::vector<ValuesShown> shows;
        const char* setAction = "";
        const char* resetAction = "";
        const char* formParam = "";
    };

    /**
     * What a page of values asks of the game, which a test gives without one.
     */
    struct ValuesHost
    {
        // the load order's values; null before the game's data is loaded and while they are read
        std::function<const cheats_tools::settings::ValueIndex*()> index;
        // what a value is at now, and what it was before its first change in the session, none while it is at that
        std::function<float(const cheats_tools::settings::ListedValue&)> value;
        std::function<std::optional<float>(const cheats_tools::settings::ListedValue&)> start;
        // whether something adds to a value or takes from it; needed for ValuesShown::Modified alone
        std::function<bool(const cheats_tools::settings::ListedValue&)> modified;
        // a row's text in the help line, before what the value was
        std::function<std::string(const cheats_tools::settings::ListedValue&, const std::string& plugin)> help;
        // runs an action as a value's change (ToolPanel::runValue)
        ui::RowRunner run;
    };

    /**
     * A page of the load order's values, as the design system's GlobalsPage: From and Show at the top of the list of the
     * values of that plugin, scrolling with it, each a row with what it is at; the panel's search narrows it by editor ID,
     * name or form ID. Developer » Globals and Player » Actor values.
     */
    class ValuesView : public ui::PageView
    {
    public:
        ValuesView(ValuesPage page, ValuesHost host)
            : _page(std::move(page)),
              _host(std::move(host)),
              _browser(_page.keys)
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _browser.markStale();
        }

        void setSource(std::optional<std::size_t> plugin);
        void setShown(ValuesShown shown);

        // the places in the index of the values listed, in the list's order, as it last took them
        [[nodiscard]] const std::vector<std::size_t>& listed() const
        {
            return _listed;
        }

    private:
        void refresh(const cheats_tools::settings::ValueIndex& index);
        bool isShown(const cheats_tools::settings::ListedValue& listed, ValuesShown shown) const;
        ui::FilterLead lead();
        std::optional<ui::PointedRow> drawValue(const cheats_tools::settings::ValueIndex& index, std::size_t row);
        [[nodiscard]] std::string textOf(std::string_view key) const;

        ValuesPage _page;
        ValuesHost _host;
        // the plugin listed, every one with none
        std::optional<std::size_t> _plugin;
        ValuesShown _shown = ValuesShown::All;

        // the From and Show lists' options, taken again with the rows
        std::vector<std::optional<std::size_t>> _sourceOptions;
        std::vector<std::string> _sourceNames;
        std::vector<std::string> _sourceCounts;
        std::vector<std::string> _shownNames;
        std::vector<std::string> _shownCounts;

        ui::FilteredList _browser;
        std::vector<std::size_t> _listed;
        ui::TypedRow _typed;
        ui::RowResults _results;
    };
}
