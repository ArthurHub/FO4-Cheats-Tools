#pragma once

#include <functional>
#include <optional>

#include <imgui.h>

#include "target/TargetFacts.h"
#include "ui/ActionRows.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::target
{
    /**
     * What the target bar asks of the game, which a test gives without one.
     */
    struct TargetBarHost
    {
        // what is picked; none while nothing is
        std::function<std::optional<cheats_tools::target::TargetFacts>()> target;
        // runs Clear as a press does (the panel's runRow)
        ui::RowRunner run;
        // opens Target » Nearby; none on that page itself, whose bar has no Nearby
        std::function<void()> openNearby;
    };

    /**
     * The target bar, as the design system's TargetBar, pinned above the rows of a page that acts on the pick: the pick's
     * name, why it needs care, its kind, form ID, plugin and distance, Point, Nearby, and Clear.
     */
    class TargetBar : public ui::PageView
    {
    public:
        explicit TargetBar(TargetBarHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;

    private:
        TargetBarHost _host;
    };
}
