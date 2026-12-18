#include "DamageView.h"

#include <imgui_internal.h>

#include "HitReadout.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Rows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"

namespace
{
    namespace controls = f4cf::imgui::controls;

    constexpr auto LAST_HITS_KEY = "page.developer.damage.lastHits";
}

namespace cheats_tools::areas::developer::debugviews
{
    /**
     * A switch of the page, in amber with the dot while on and the favorite star in its slot, a press flipping it; the
     * row's pointed state where the ray is on it.
     */
    std::optional<ui::PointedRow> DamageView::drawSwitch(const std::string& id)
    {
        const auto name = common::text("action." + id);
        const bool on = _host.on(id);
        const ui::RowFavorite favorite{ .action = id };
        const auto row = ui::drawSwitchRow({ .name = name, .on = on, .key = id, .favorite = &favorite }, _results, [id] {
            return common::text("action." + id + ".help");
        });
        if (row.pressed) {
            _host.run(id, { { actions::ON_PARAM, !on } }, _results.keeper(id));
        }
        return row.pointed;
    }

    /**
     * The damage readout's switch and Hits you take's; then Last hits under its heading, each hit a read-only line of who and where, and the damage, with the rest of
     * what the hit data says muted under it, in the order
     * the readout keeps them; with none, a line that says so. Last hits takes the height the switches leave and scrolls.
     */
    std::optional<ui::PointedRow> DamageView::draw(const float width, const float height)
    {
        const float top = ImGui::GetCursorPosY();
        std::optional<ui::PointedRow> pointed = drawSwitch(DAMAGE);
        if (auto taken = drawSwitch(DAMAGE_TAKEN)) {
            pointed = std::move(taken);
        }
        const bool on = _host.on(DAMAGE) || _host.on(DAMAGE_TAKEN);

        const auto heading = common::text(LAST_HITS_KEY);
        controls::sectionHeading(heading, ImGui::GetCursorScreenPos().x + width);
        const auto hits = _host.hits();
        const float listHeight = (std::max)(height - (ImGui::GetCursorPosY() - top), ImGui::GetFrameHeight());
        ImGui::BeginChild("##lastHits", ImVec2(width, listHeight), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
        if (hits.empty()) {
            ui::drawText(common::text(on ? "page.developer.damage.none" : "page.developer.damage.off"), controls::rowWidth());
        }
        for (std::size_t i = 0; i < hits.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            ImGui::BeginGroup();
            controls::labelledValue(hits[i].who, hits[i].damage, { .slot = ui::slotWidth() });
            if (!hits[i].detail.empty()) {
                ui::drawMutedText(hits[i].detail, controls::rowWidth());
            }
            ImGui::EndGroup();
            if (ImGui::IsItemHovered()) {
                pointed = ui::PointedRow{ .text = heading, .help = common::text(LAST_HITS_KEY + std::string(".help")) };
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        return pointed;
    }
}
