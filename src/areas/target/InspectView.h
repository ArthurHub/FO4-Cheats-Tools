#pragma once

#include <functional>
#include <optional>
#include <vector>

#include "target/Inspection.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::target
{
    /**
     * Target » Inspect, as the design system's InspectList: what the game has of the pick, read-only, its reference and
     * then its base record, a line a property. The target bar is the page's, pinned above it.
     */
    class InspectView : public ui::PageView
    {
    public:
        // what to show, read each frame the page is drawn; none while nothing is picked
        using Read = std::function<std::optional<std::vector<cheats_tools::target::InspectSection>>()>;

        explicit InspectView(Read read)
            : _read(std::move(read))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;

    private:
        Read _read;
    };
}
