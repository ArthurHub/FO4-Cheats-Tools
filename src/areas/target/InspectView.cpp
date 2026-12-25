#include "InspectView.h"

#include "core/common/Texts.h"
#include "core/imgui/controls/Rows.h"
#include "ui/ActionRows.h"
#include "ui/Theme.h"

namespace cheats_tools::areas::target
{
    /**
     * The sections at the cursor, in a width. The help line has a line's whole value, which the line cuts where it is long,
     * and what the property is. A thing with no script says so, as one not attached is what its author looks for.
     */
    std::optional<ui::PointedRow> InspectView::draw(const float width, [[maybe_unused]] const float height)
    {
        const auto sections = _read();
        if (!sections) {
            ui::drawMutedText(common::text("inspect.none"), width);
            return std::nullopt;
        }
        std::optional<ui::PointedRow> pointed;
        for (const auto& section : *sections) {
            ui::controls::sectionHeading(common::text("inspect.section." + section.id), ImGui::GetCursorScreenPos().x + width);
            // the lines make a table, with nothing between them
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
            for (const auto& [id, value, note] : section.lines) {
                const auto key = common::text("inspect." + id);
                if (ui::drawPropLine(key, value, width, note)) {
                    auto help = note.empty() ? value + "." : common::formatText("inspect.valueNote", value, note);
                    if (const auto about = "inspect." + id + ".help"; common::Texts::get().has(about)) {
                        help += " " + common::text(about);
                    }
                    pointed = ui::PointedRow{ .text = key, .help = std::move(help) };
                }
            }
            ImGui::Dummy(ImVec2(width, ui::look().space2));
            ImGui::PopStyleVar();
        }
        if (auto row = _scripts.draw(_picked(), width)) {
            pointed = std::move(row);
        }
        if (!_scripts.any()) {
            ui::drawMutedText(common::text("inspect.scripts.none"), width);
        }
        return pointed;
    }
}
