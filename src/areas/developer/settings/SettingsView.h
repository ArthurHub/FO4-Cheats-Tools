#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "settings/SettingIndex.h"
#include "ui/EditRow.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::developer::settings
{
    /**
     * What Developer » Game settings asks of the game, which a test gives without one.
     */
    struct SettingsHost
    {
        // the game's settings; null before the game's data is loaded and while they are read
        std::function<const cheats_tools::settings::SettingIndex*()> index;
        // a setting's value now, and the game's own while the mod holds another, none while it does not
        std::function<cheats_tools::settings::SettingValue(const cheats_tools::settings::Setting&)> value;
        std::function<std::optional<cheats_tools::settings::SettingValue>(const cheats_tools::settings::Setting&)> start;
        // runs an action as a value's change (ToolPanel::runValue)
        ui::RowRunner run;
    };

    /**
     * Developer » Game settings, as the design system's GameSettingsPage: Source, Type and Show at the top of the list
     * of the game's settings, scrolling with it, in folding sections by where they are kept; the panel's search narrows
     * it by name. A game setting is edited in its row, an INI setting and a preference are read only.
     */
    class SettingsView : public ui::PageView
    {
    public:
        explicit SettingsView(SettingsHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        void textsChanged() override
        {
            _browser.markStale();
        }

        void setSource(std::optional<cheats_tools::settings::SettingSource> source);
        void setKind(std::optional<cheats_tools::settings::SettingKind> kind);
        void setChangedOnly(bool changedOnly);

        // the sections' ids and their settings' places in the index, in the list's order, as it last took them
        [[nodiscard]] const std::vector<std::pair<std::string, std::vector<std::size_t>>>& sections() const
        {
            return _sections;
        }

    private:
        void refresh(const cheats_tools::settings::SettingIndex& index);
        ui::FilterLead lead();
        std::optional<ui::PointedRow> drawSetting(const cheats_tools::settings::Setting& setting, ui::ListRow place);

        SettingsHost _host;
        // the source and the kind listed, every one with none, and whether only the changed ones are
        std::optional<cheats_tools::settings::SettingSource> _source;
        std::optional<cheats_tools::settings::SettingKind> _kind;
        bool _changedOnly = false;

        // the options of Source, Type and Show, the first of each every one, and their counts, taken again with the rows
        std::vector<std::string> _sourceNames;
        std::vector<std::string> _sourceCounts;
        std::vector<std::string> _kindNames;
        std::vector<std::string> _kindCounts;
        std::vector<std::string> _shownNames;
        std::vector<std::string> _shownCounts;

        ui::FilteredList _browser{ { .filters = "settings.filters",
            .options = "",
            .section = "settings.section",
            .notReadYet = "settings.notReadYet",
            .nothingHere = "settings.nothingHere",
            .nothingMatches = "settings.nothingMatches",
            .matchesElsewhere = "settings.matchesElsewhere" } };
        std::vector<std::pair<std::string, std::vector<std::size_t>>> _sections;
        std::size_t _listed = 0;
        ui::TypedRow _typed;
        ui::RowResults _results;
    };
}
