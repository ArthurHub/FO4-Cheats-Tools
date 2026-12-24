#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include "lists/LeveledIndex.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::developer::lists
{
    /**
     * What a leveled list's page asks of the game, which a test gives without one.
     */
    struct ListPageHost
    {
        // the list as the game has it now; none for one not in the game
        std::function<std::optional<cheats_tools::lists::LeveledFacts>(std::uint32_t formId)> facts;
        // opens the page of a list in it, a level down
        std::function<void(std::uint32_t formId)> open;
        ui::RowRunner run;
    };

    // how often the page reads its list again while it is shown, in seconds: a script may add to it
    inline constexpr double LIST_FACTS_SECONDS = 1.0;

    /**
     * A leveled list's page, as the design system's LeveledListPage, a page under Developer » Leveled lists and under
     * the page of a list that holds it: its table, Roll (or Spawn, for NPCs) in an amount, then its entries under folding
     * headings with their counts: the lists in it, each with Open, and the items or NPCs, each a read-only line, both
     * from the lowest level, a script's marked. A page each list, so Back finds the one before as it was left; owned by
     * shared pointers, as a roll's result may come after the page is closed.
     */
    class ListPageView : public ui::PageView, public std::enable_shared_from_this<ListPageView>
    {
    public:
        ListPageView(ListPageHost host, const std::uint32_t formId)
            : _host(std::move(host)),
              _formId(formId)
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;

    private:
        std::optional<ui::PointedRow> drawTable(float width) const;
        std::optional<ui::PointedRow> drawGive();
        std::optional<ui::PointedRow> drawLists(float width);
        std::optional<ui::PointedRow> drawThings(float width);

        ListPageHost _host;
        std::uint32_t _formId = 0;
        std::optional<cheats_tools::lists::LeveledFacts> _facts;
        // when the list was last read (ImGui's time), below 0 to read it on the next frame
        double _readAt = -1.0;
        // the amount's place among the stops
        std::size_t _stop = 0;
        bool _listsFolded = false;
        bool _thingsFolded = false;
        ui::RowResults _results;
    };
}
