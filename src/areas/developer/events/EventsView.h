#pragma once

#include <cstddef>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <utility>

#include "events/EventLog.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::developer::events
{
    /**
     * What Developer » Events asks of the game, which a test gives without one.
     */
    struct EventsHost
    {
        // whether the events are watched now
        std::function<bool()> on;
        // whether a group of events is watched while it is on, and changes that
        std::function<bool(cheats_tools::events::EventGroup group)> watches;
        std::function<void(cheats_tools::events::EventGroup group, bool on)> setWatches;
        // whether only the events of the target are kept, and changes that
        std::function<bool()> targetOnly;
        std::function<void(bool on)> setTargetOnly;
        // the events, the newest first
        std::function<const std::deque<cheats_tools::events::EventLine>&()> lines;
        // when an event came, and what the help line says of it
        std::function<std::string(const cheats_tools::events::EventLine& line)> timeText;
        std::function<std::string(const cheats_tools::events::EventLine& line)> lineHelp;
        // empties the events
        std::function<void()> clear;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
    };

    /**
     * Developer » Events, as the design system's EventsPage: the watch's switch, what to watch under a heading that folds,
     * folded at first, then how many events there are, with Clear, and the events as they come, the newest first, a read-only line each. The panel's
     * search narrows them.
     */
    class EventsView : public ui::PageView
    {
    public:
        explicit EventsView(EventsHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;

    private:
        std::optional<ui::PointedRow> drawWatch();
        std::optional<ui::PointedRow> drawChoices(float width);
        std::optional<ui::PointedRow> drawClear();
        std::optional<ui::PointedRow> drawLines(float width) const;
        [[nodiscard]] bool isFound(const cheats_tools::events::EventLine& line) const;

        EventsHost _host;
        search::SearchQuery _query;
        bool _choicesFolded = true;
        ui::RowResults _results;
    };
}
