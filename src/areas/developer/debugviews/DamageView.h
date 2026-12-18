#pragma once

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ui/ActionRows.h"
#include "ui/PageView.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::developer::debugviews
{
    /**
     * A line of Last hits: who was hit and where, and the damage as the page says it.
     */
    struct HitLine
    {
        std::string who;
        std::string damage;
        // the rest of what the hit data says, a muted line under it; empty for none
        std::string detail;
    };

    /**
     * What Developer » Damage asks of the game, which a test gives without one.
     */
    struct DamageHost
    {
        // whether a switch of the page is on: the damage readout (DAMAGE) or Hits you take (DAMAGE_TAKEN)
        std::function<bool(const std::string& id)> on;
        // Last hits, the newest first
        std::function<std::vector<HitLine>()> hits;
        // runs a row's action with its params as a press does (the panel's runRow), giving the row its result
        ui::RowRunner run;
    };

    /**
     * Developer » Damage, as the design system's DamagePage: the damage readout's switch and Hits you take's, each with
     * the favorite star, then Last hits under a plain heading, a read-only line per hit, the newest first, or a line saying there is none.
     */
    class DamageView : public ui::PageView
    {
    public:
        explicit DamageView(DamageHost host)
            : _host(std::move(host))
        {}

        std::optional<ui::PointedRow> draw(float width, float height) override;

    private:
        std::optional<ui::PointedRow> drawSwitch(const std::string& id);

        DamageHost _host;
        ui::RowResults _results;
    };
}
