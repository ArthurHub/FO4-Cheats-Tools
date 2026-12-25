#include "SectionedListPane.h"

#include <array>
#include <span>
#include <string>

#include <imgui_internal.h>

#include "ActionRows.h"
#include "Drawing.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::colors;
    using cheats_tools::ui::look;

    /**
     * How far a section's heading and rows are set in for its depth.
     */
    float indentOf(const cheats_tools::ui::ListSection& section)
    {
        return static_cast<float>(section.depth) * look().space4;
    }

    /**
     * A section's heading at the cursor: with folding headings, a folding row with its count, none for a section with a
     * help of its own, which a press folds or opens and whose target is `section:<id>`; with plain ones, its name.
     */
    std::optional<cheats_tools::ui::PointedRow> drawHeading(cheats_tools::ui::SectionedList& list, const std::size_t place, const float width, const std::string& help)
    {
        const auto& section = list.sections()[place];
        const auto pos = ImGui::GetCursorScreenPos();
        if (list.headings() == cheats_tools::ui::Headings::Plain) {
            controls::sectionHeading(section.name, pos.x + width, {}, look().controlHeight);
            return std::nullopt;
        }
        std::optional<cheats_tools::ui::PointedRow> pointed;
        bool folded = list.folded(section.id);
        ImGui::PushID(section.id.c_str());
        const auto row = controls::addFoldingRow("##section", folded);
        ImGui::PopID();
        if (row.pressed) {
            controls::get().pulse();
            list.toggle(section.id);
        }
        if (row.shown) {
            const std::array counts{ controls::MarkedCount{ .mark = controls::CountMark::None, .text = std::to_string(section.count), .color = colors().muted } };
            const float indent = indentOf(section);
            controls::drawFoldingHeading(section.name, ImVec2(pos.x + indent, pos.y), width - indent, folded, std::span(counts).first(section.help.empty() ? 1 : 0));
            controls::targets().add(controls::target::ROW, "section:" + section.id, ImRect(pos, ImVec2(pos.x + width, pos.y + look().controlHeight)));
        }
        if (row.pointed) {
            const auto end = folded ? ".helpFolded" : ".help";
            pointed = cheats_tools::ui::PointedRow{ .text = section.name,
                .help = section.help.empty() ? common::pluralText(help + end, section.count, section.count) : common::text(section.help + end) };
        }
        return pointed;
    }
}

namespace cheats_tools::ui
{
    /**
     * The list in a scrolling pane of its own: the lead block, then the sections, each one's heading a control high and
     * its rows a row and a gap apart, the rows of a section under another set in with its heading and ending where the
     * others do. Only the lines in sight are drawn, and the pinned row. With no section it says the pane's empty text.
     * A list taken again starts at its top. Returns what the ray is on, for the help line.
     */
    std::optional<PointedRow> drawSectionedList(SectionedList& list, const ListPane& pane)
    {
        std::optional<PointedRow> pointed;
        if (ImGui::BeginChild(pane.id, pane.size, ImGuiChildFlags_None, ImGuiWindowFlags_None)) {
            if (list.takeScrollToTop()) {
                ImGui::SetScrollY(0.0f);
            }
            const float rowWidth = controls::rowWidth();
            const float left = ImGui::GetCursorPosX();
            const float base = ImGui::GetCursorPosY();
            if (pane.lead) {
                ImGui::SetCursorPos(ImVec2(left, base));
                if (auto leadPointed = pane.lead(left, base)) {
                    pointed = std::move(leadPointed);
                }
            }
            float height = pane.leadHeight;
            if (list.sections().empty()) {
                ImGui::SetCursorPos(ImVec2(left, base + height));
                drawMutedText(pane.empty, rowWidth);
                height += look().controlHeight;
            } else {
                const float top = ImGui::GetScrollY() - base;
                const auto layout = list.layout(top,
                    top + ImGui::GetWindowHeight(),
                    { .heading = look().controlHeight, .row = look().controlHeight + look().space2 },
                    pane.leadHeight,
                    pane.pinned);
                for (const auto& line : layout.lines) {
                    if (!line.row) {
                        ImGui::SetCursorPos(ImVec2(left, base + line.y));
                        if (auto headingPointed = drawHeading(list, line.section, rowWidth, pane.headingHelp)) {
                            pointed = std::move(headingPointed);
                        }
                        continue;
                    }
                    const float indent = indentOf(list.sections()[line.section]);
                    ImGui::SetCursorPos(ImVec2(left + indent, base + line.y));
                    // a row in two sections is two rows
                    ImGui::PushID(static_cast<int>(line.section));
                    if (auto rowPointed = pane.drawRow(line.section, *line.row, rowWidth - indent)) {
                        pointed = std::move(rowPointed);
                    }
                    ImGui::PopID();
                }
                height = layout.height;
            }
            // the list's whole height, which its scroll bar is of
            ImGui::SetCursorPosY(base + height);
            ImGui::Dummy(ImVec2(0.0f, 0.0f));
        }
        ImGui::EndChild();
        return pointed;
    }
}
