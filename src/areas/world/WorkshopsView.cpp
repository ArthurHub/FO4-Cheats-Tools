#include "WorkshopsView.h"

#include "core/common/Texts.h"
#include "ui/ActionRows.h"

namespace cheats_tools::areas::world
{
    /**
     * The settlement's line at the cursor; its help line says what the page acts on.
     */
    std::optional<ui::PointedRow> WorkshopsView::draw(const float width, [[maybe_unused]] const float height)
    {
        const auto settlement = _settlement ? _settlement() : std::nullopt;
        const auto key = common::text("workshop.settlement");
        const auto value = settlement ? *settlement : common::text("workshop.settlement.none");
        if (ui::drawPropLine(key, value, width)) {
            return ui::PointedRow{ .text = key, .help = common::text(settlement ? "workshop.settlement.help" : "workshop.notInSettlement") };
        }
        return std::nullopt;
    }
}
