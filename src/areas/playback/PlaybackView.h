#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "records/RecordIndex.h"
#include "ui/ActionRows.h"
#include "ui/FilteredList.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::playback
{
    /**
     * What a page of things to play is of: the keys of its list, of From, its choice of every plugin and a row's texts, and
     * the ids of the actions that play one, with the parameter it takes its form by, and stop it.
     */
    struct PlaybackPage
    {
        ui::FilteredKeys keys;
        const char* listId = "";
        const char* fromKey = "";
        const char* allPlugins = "";
        const char* playText = "";
        const char* playingText = "";
        const char* playAction = "";
        const char* stopAction = "";
        const char* formParam = "";
        // where it is played from: the choice's key, which has its `.you` and `.target`; empty for no choice
        const char* whereKey = "";
        const char* atTargetParam = "";
    };

    /**
     * What a page of things to play asks of the game, which a test gives without one.
     */
    struct PlaybackHost
    {
        // the load order's idles or sounds; null before the game's data is loaded and while they are read
        std::function<const cheats_tools::records::RecordIndex*()> index;
        // the form ID of the one a row marks as playing, the last one played where the game does not tell; 0 for none
        std::function<std::uint32_t()> playing;
        // why there is nothing to stop; empty where Stop runs
        std::function<std::string()> whyNotStop;
        // why none can be played now, as nothing is picked; empty where one can
        std::function<std::string(bool atTarget)> whyNot;
        // a row's text in the help line
        std::function<std::string(const cheats_tools::records::ListedRecord&, const std::string& plugin)> help;
        // whether one has conditions, and opens their page; not given where the page's things have none
        std::function<bool(const cheats_tools::records::ListedRecord&)> hasConditions;
        std::function<void(const cheats_tools::records::ListedRecord&)> openConditions;
        ui::RowRunner run;
    };

    /**
     * A page of the load order's idles (Target » Animations) or sounds (Developer » Sounds), as the design system's
     * SoundsPage: From, where it is played where the page has the choice, and Stop at the top of the list, scrolling with it;
     * then a row each with Play, and Conditions where it has any. The panel's search narrows the list.
     */
    class PlaybackView : public ui::PageView
    {
    public:
        PlaybackView(PlaybackPage page, PlaybackHost host)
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

        // the places in the index of the rows listed, as the page last took them
        [[nodiscard]] const std::vector<std::size_t>& listed() const
        {
            return _listed;
        }

    private:
        void refresh(const cheats_tools::records::RecordIndex& index);
        ui::FilterLead lead(const cheats_tools::records::RecordIndex& index);
        std::optional<ui::PointedRow> drawStop(const cheats_tools::records::RecordIndex& index, const ImVec2& pos);
        std::optional<ui::PointedRow> drawRow(const cheats_tools::records::RecordIndex& index, std::size_t place);

        PlaybackPage _page;
        PlaybackHost _host;
        // the plugin listed, every one with none; played at the target rather than at the player
        std::optional<std::size_t> _plugin;
        bool _atTarget = false;

        ui::FilteredList _browser;
        std::vector<std::size_t> _listed;
        std::vector<std::optional<std::size_t>> _sourceOptions;
        std::vector<std::string> _sourceNames;
        std::vector<std::string> _sourceCounts;
        std::vector<std::string> _whereNames;
        ui::RowResults _results;
        std::size_t _noStop = 0;
    };
}
