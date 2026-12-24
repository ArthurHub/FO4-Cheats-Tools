#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "Pages.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::ui
{
    /**
     * Where the panel is: the front page (no area), or a page of an area by their places in the area list, and on it
     * a page under it (a quest's page under World » Quests), which the panel keeps, with any opened from that one.
     */
    struct Selection
    {
        std::optional<std::size_t> area;
        std::size_t page = 0;
        bool child = false;

        [[nodiscard]] bool isFrontPage() const
        {
            return !area.has_value();
        }

        bool operator==(const Selection&) const = default;
    };

    /**
     * Moving between the front page and the pages of the areas, as the design has it: selecting an area opens its first
     * page, a page opens a page under it, and Back goes from that to its page, from a page to its area's first page,
     * from there to the front page, and from the front page closes the panel. Each move returns whether the selection
     * changed.
     */
    class Navigation
    {
    public:
        [[nodiscard]] const Selection& selection() const
        {
            return _selection;
        }

        bool openFrontPage();
        bool openArea(const std::vector<Area>& areas, std::size_t area);
        bool openPage(const std::vector<Area>& areas, std::size_t area, std::size_t page);
        bool openChild();
        bool back();
        void fit(const std::vector<Area>& areas);

    private:
        bool select(Selection selection);

        Selection _selection;
    };
}
