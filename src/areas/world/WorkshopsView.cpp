#include "WorkshopsView.h"

#include "areas/pointing/PlaceWhere.h"
#include "core/common/Texts.h"
#include "ui/ActionRows.h"

namespace cheats_tools::areas::world
{
    /**
     * The settlement's line at the cursor, whose help line says what the page acts on, and Where under it.
     */
    std::optional<ui::PointedRow> WorkshopsView::draw(const float width, [[maybe_unused]] const float height)
    {
        const auto settlement = _settlement ? _settlement() : std::nullopt;
        const auto key = common::text("workshop.settlement");
        const auto value = settlement ? *settlement : common::text("workshop.settlement.none");
        std::optional<ui::PointedRow> pointed;
        if (ui::drawPropLine(key, value, width)) {
            pointed = ui::PointedRow{ .text = key, .help = common::text(settlement ? "workshop.settlement.help" : "workshop.notInSettlement") };
        }
        if (auto where = areas::pointing::drawWhere(ImGui::GetCursorScreenPos())) {
            pointed = std::move(where);
        }
        return pointed;
    }
}
