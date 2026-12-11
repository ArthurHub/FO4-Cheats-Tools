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
     * The damage readout's switch, in amber with the dot while on and the favorite star in its slot, a press flipping
     * it; then Last hits under its heading, each hit a read-only line of who and where, and the damage, with the rest of
     * what the hit data says muted under it, in the order
     * the readout keeps them; with none, a line that says so. Last hits takes the height the switch leaves and scrolls.
     */
    std::optional<ui::PointedRow> DamageView::draw(const float width, const float height)
    {
        std::optional<ui::PointedRow> pointed;
        const float top = ImGui::GetCursorPosY();
        const auto name = common::text(std::string("action.") + DAMAGE);
        const bool on = _host.on();
        const ui::RowFavorite favorite{ .action = DAMAGE };
        const auto row = ui::drawSwitchRow({ .name = name, .on = on, .mark = _result.mark(), .key = DAMAGE, .favorite = &favorite });
        _result.follow(row.hovered);
        if (row.pressed) {
            _host.run(DAMAGE, { { "on", !on } }, [this](const actions::ActionResult& result) {
                _result.set(result);
            });
        }
        if (row.onStar) {
            pointed = ui::favoritePointed();
        } else if (row.hovered) {
            ui::PointedRow help{ .text = name, .help = common::text(std::string("action.") + DAMAGE + ".help") };
            _result.tell(help);
            pointed = std::move(help);
        }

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
