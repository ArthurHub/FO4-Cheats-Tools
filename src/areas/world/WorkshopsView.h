#pragma once

#include <functional>
#include <optional>
#include <string>

#include "ui/PageView.h"

namespace cheats_tools::areas::world
{
    /**
     * The line above World » Workshops' rows: the settlement the player is in, as the design's prop-row, or that there
     * is none. The rows under it act on that settlement.
     */
    class WorkshopsView : public ui::PageView
    {
    public:
        // the settlement the player is in; none outside one
        explicit WorkshopsView(std::function<std::optional<std::string>()> settlement)
            : _settlement(std::move(settlement))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;

    private:
        std::function<std::optional<std::string>()> _settlement;
    };
}
