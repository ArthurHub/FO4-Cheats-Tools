#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include "areas/scripts/ScriptSections.h"
#include "target/Inspection.h"
#include "ui/PageView.h"

namespace cheats_tools::areas::target
{
    /**
     * Target » Inspect, as the design system's InspectList: what the game has of the pick, read-only, its reference and
     * then its base record, a line a property, and the scripts attached to it (ScriptSections). The target bar is the page's, pinned above it.
     */
    class InspectView : public ui::PageView
    {
    public:
        // what to show, read each frame the page is drawn; none while nothing is picked
        using Read = std::function<std::optional<std::vector<cheats_tools::target::InspectSection>>()>;

        // the picked reference's form ID, 0 for none
        using Picked = std::function<std::uint32_t()>;

        InspectView(Read read, Picked picked, scripts::ScriptSections::Read readScripts)
            : _read(std::move(read)),
              _picked(std::move(picked)),
              _scripts(std::move(readScripts))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;

        void shown(bool) override
        {
            _scripts.readAgain();
        }

    private:
        Read _read;
        Picked _picked;
        scripts::ScriptSections _scripts;
    };
}
