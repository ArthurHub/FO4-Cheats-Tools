#include "NameRow.h"

#include <format>

#include <imgui_internal.h>

#include "Drawing.h"
#include "Rows.h"
#include "core/imgui/controls/Frames.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Sliders.h"
#include "core/imgui/controls/Targets.h"
#include "core/imgui/controls/Text.h"
#include "core/imgui/controls/TextInputs.h"

namespace cheats_tools::ui
{
    /**
     * The row at a place: the label at its left; in the control column the field, which a press starts on the
     * framework's keyboard, its placeholder muted while it is empty, and the button in the value's place, as an action
     * row's; the slot left empty so the controls line up. The field is the row's `row` target by its key, the button a
     * `button` target, `<key>/<its text>`. The button, or the keyboard's Enter, gives the name, the edit ended first.
     * A disabled row is dimmed, its field and button pressed by nothing; the name drops its excluded characters as an
     * edit is written.
     */
    NameRowDrawn NameRow::draw(const ImVec2& pos, const NameRowSpec& spec)
    {
        NameRowDrawn drawn;
        const float rowRight = pos.x + controls::rowWidth();
        const float right = rowRight - slotWidth();
        const float valueWidth = controls::SliderLayout{}.valueWidth;
        const auto buttonBox = controls::controlBox(right - valueWidth, pos.y, valueWidth);
        const auto fieldBox = controls::controlBox(right - controls::CONTROL_COLUMN_WIDTH, pos.y, controls::CONTROL_COLUMN_WIDTH - valueWidth - look().space2);
        ImGui::PushID(spec.key.data(), spec.key.data() + spec.key.size());
        ImGui::BeginDisabled(spec.disabled);

        // the field, pressed to start its edit, which the keyboard types
        const auto id = ImGui::GetID("name");
        const bool edited = controls::get().isTextEdited(id);
        bool pressed = false;
        if (!edited) {
            ImGui::SetCursorScreenPos(fieldBox.Min);
            pressed = ImGui::InvisibleButton("field", fieldBox.GetSize());
            drawn.onField = ImGui::IsItemHovered();
        }
        const auto edit = controls::textEdit(id, fieldBox, pressed, _name, { .maxLength = spec.maxLength });
        if (edit.write) {
            _name = *edit.write;
            std::erase_if(_name, [&spec](const char c) {
                return spec.excluded.find(c) != std::string_view::npos;
            });
        }
        if (pressed || edit.pulse) {
            controls::get().pulse();
        }
        if (!controls::get().isTextEdited(id)) {
            controls::drawTextInput(fieldBox, _name, controls::Tone::Normal);
            if (_name.empty()) {
                const float padding = controls::textInputPadding();
                controls::drawText(fieldBox.Min.x + padding, fieldBox.Max.x - padding, fieldBox.Min.y, fieldBox.GetHeight(), colors().muted, spec.placeholder);
            }
        }
        controls::targets().add(controls::target::ROW, spec.key, fieldBox);
        // the keyboard's Enter ends the edit and gives the name
        const bool enter = _wasEdited && !controls::get().isTextEdited(id) && (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter));
        _wasEdited = controls::get().isTextEdited(id);

        // the button, as an action row's
        ImGui::SetCursorScreenPos(buttonBox.Min);
        const bool saved = ImGui::InvisibleButton("button", buttonBox.GetSize());
        drawn.onButton = ImGui::IsItemHovered();
        const auto color = controls::drawButtonFrame(buttonBox, drawn.onButton, ImGui::IsItemActive(), controls::Tone::Normal);
        controls::drawTextIn(buttonBox, spec.buttonText, color, 0.5f);
        controls::targets().add(controls::target::BUTTON, std::format("{}/{}", spec.key, spec.buttonText), buttonBox);
        if (saved) {
            controls::get().pulse();
        }
        drawn.given = !spec.disabled && (saved || enter);
        if (drawn.given && controls::get().isTextEdited(id)) {
            controls::get().endTextEdit();
        }

        // the row under them, the last item, which the ray points
        ImGui::SetCursorScreenPos(pos);
        const auto row = controls::addRow(false);
        drawn.hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) || row.pointed;
        if (row.shown) {
            controls::drawRowLabel(pos, fieldBox.Min.x - look().space3, spec.label, spec.mark);
        }
        ImGui::EndDisabled();
        ImGui::PopID();
        return drawn;
    }
}
