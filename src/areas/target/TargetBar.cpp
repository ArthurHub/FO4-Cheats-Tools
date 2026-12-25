#include "TargetBar.h"

#include <format>
#include <string>
#include <vector>

#include <imgui_internal.h>

#include "TargetActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Frames.h"
#include "core/imgui/controls/Icons.h"
#include "core/imgui/controls/Marks.h"
#include "core/imgui/controls/Targets.h"
#include "core/imgui/controls/Text.h"
#include "ui/Drawing.h"
#include "ui/Theme.h"

using cheats_tools::target::Care;
using cheats_tools::target::TargetFacts;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::colors;
    using cheats_tools::ui::look;

    constexpr auto SEPARATOR = " \xC2\xB7 ";

    /**
     * The key of the texts of why a target needs care.
     */
    std::string careKey(const Care care)
    {
        return care == Care::QuestCritical ? "target.care.questCritical" : "target.care.persistent";
    }

    /**
     * What follows the name: an actor's kind and form ID, or a reference's with its base's, the plugin, and where it is:
     * spawned by this mod, else its distance, or that it is not loaded; and that it is disabled.
     */
    std::string metaText(const TargetFacts& target)
    {
        const auto formId = std::format("{:08X}", target.formId);
        auto text = target.actor ? common::text("target.actor") + SEPARATOR + formId
                                 : common::formatText("target.reference", formId) + SEPARATOR + common::formatText("target.base", std::format("{:08X}", target.baseId));
        if (!target.plugin.empty()) {
            text += SEPARATOR + target.plugin;
        }
        text += SEPARATOR;
        text += target.spawned  ? common::text("target.spawned")
                : target.meters ? common::formatText("target.meters", std::format("{:.0f}", *target.meters))
                                : common::text("target.notLoaded");
        if (target.disabled) {
            text += SEPARATOR + common::text("target.disabled");
        }
        return text;
    }

    /**
     * Nearby's icon in a box of 24, as the design draws it: three lines with a square before each, a list.
     */
    void drawListIcon(const ImVec2& center, const ImU32 color)
    {
        const auto drawList = ImGui::GetWindowDrawList();
        const ImVec2 origin(center.x - controls::ICON_SIZE * 0.5f, center.y - controls::ICON_SIZE * 0.5f);
        for (const float y : { 6.0f, 12.0f, 18.0f }) {
            drawList->AddLine(ImVec2(origin.x + 9.0f, origin.y + y), ImVec2(origin.x + 20.0f, origin.y + y), color, controls::ICON_THICKNESS);
            drawList->AddRectFilled(ImVec2(origin.x + 3.5f, origin.y + y - 1.5f), ImVec2(origin.x + 6.5f, origin.y + y + 1.5f), color);
        }
    }

    /**
     * Point's icon in a box of 24, as the design draws it: a ray from the hand, a dot, to a ring around what it is on.
     */
    void drawPointIcon(const ImVec2& center, const ImU32 color)
    {
        const auto drawList = ImGui::GetWindowDrawList();
        const ImVec2 origin(center.x - controls::ICON_SIZE * 0.5f, center.y - controls::ICON_SIZE * 0.5f);
        drawList->AddCircleFilled(ImVec2(origin.x + 5.0f, origin.y + 19.0f), 2.5f, color);
        drawList->AddLine(ImVec2(origin.x + 5.0f, origin.y + 19.0f), ImVec2(origin.x + 13.0f, origin.y + 11.0f), color, controls::ICON_THICKNESS);
        drawList->AddCircle(ImVec2(origin.x + 16.5f, origin.y + 7.5f), 4.5f, color, 0, controls::ICON_THICKNESS);
    }

    /**
     * A button of the bar in its box, Point, Nearby or Clear, set off by a line and drawn as the bar's part, its icon the
     * caller's. A target of kind `button` by the key. Returns whether it was pressed, and tells whether the ray is on it.
     */
    bool drawBarButton(const char* key, const ImRect& box, const ImU32 lineColor, bool& pointed)
    {
        ImGui::SetCursorScreenPos(box.Min);
        const bool pressed = ImGui::InvisibleButton(key, box.GetSize());
        pointed = ImGui::IsItemHovered();
        controls::targets().add(controls::target::BUTTON, key, box);
        const auto drawList = ImGui::GetWindowDrawList();
        if (pointed) {
            drawList->AddRectFilled(box.Min, box.Max, ImGui::IsItemActive() ? colors().pressed : colors().hover);
        }
        drawList->AddLine(ImVec2(box.Min.x, box.Min.y), ImVec2(box.Min.x, box.Max.y), lineColor, look().frameBorderSize);
        if (pressed) {
            controls::get().pulse();
        }
        return pressed;
    }
}

namespace cheats_tools::areas::target
{
    /**
     * The bar at the cursor, in a width: a control high on the plate, outlined in the pick's accent with the crosshair; the
     * name, the warning mark and why it needs care, then the rest muted, cut where it is too long; and its buttons at the
     * right end. With nothing picked, its outline is a frame's, it says how to pick, and it has no Clear.
     */
    std::optional<ui::PointedRow> TargetBar::draw(const float width, [[maybe_unused]] const float height)
    {
        const auto target = _host.target();
        const auto pos = ImGui::GetCursorScreenPos();
        const float size = look().controlHeight;
        const ImRect bar(pos, ImVec2(pos.x + width, pos.y + size));
        const ImU32 lineColor = target ? theme::color::ACCENT : colors().frameBorder;
        ImGui::GetWindowDrawList()->AddRectFilled(bar.Min, bar.Max, colors().plate, look().frameRounding);

        std::optional<ui::PointedRow> pointed;
        const float border = look().frameBorderSize;
        float right = bar.Max.x;
        // a button at the right end of what is left of the bar; its box within the bar's outline
        const auto button = [&](const char* key, const std::string& textKey, const auto& drawButtonIcon) {
            const ImRect box(ImVec2(right - size, bar.Min.y + border), ImVec2(right - border, bar.Max.y - border));
            bool onButton = false;
            const bool pressed = drawBarButton(key, box, lineColor, onButton);
            drawButtonIcon(box.GetCenter());
            if (onButton) {
                pointed = ui::PointedRow{ .text = common::text(textKey), .help = common::text(textKey + ".help") };
            }
            right = box.Min.x;
            return pressed;
        };
        const bool clear = target && button(CLEAR, std::string("action.") + CLEAR, [](const ImVec2& center) {
            controls::drawIcon(controls::Icon::Cross, center, colors().accent);
        });
        const bool nearby = _host.openNearby && button("target.nearby", "target.nearby", [](const ImVec2& center) {
            drawListIcon(center, colors().accent);
        });
        const bool point = button(POINT, std::string("action.") + POINT, [](const ImVec2& center) {
            drawPointIcon(center, colors().accent);
        });
        controls::drawOutline(bar.Min, bar.Max, lineColor);

        const float iconLeft = pos.x + look().space3;
        controls::drawIcon(controls::Icon::Target, ImVec2(iconLeft + controls::ICON_SIZE * 0.5f, bar.GetCenter().y), target ? theme::color::ACCENT : colors().muted);
        const auto noneKey = std::string(_host.openNearby ? "target.none" : "target.none.nearby");
        const auto meta = target ? metaText(*target) : common::text(noneKey);
        const auto care = target && target->care != Care::None ? common::text(careKey(target->care)) : std::string();
        // the gaps between the parts, as spaces of the line
        const std::string gap = "  ";
        std::vector<controls::TextPiece> pieces;
        if (target) {
            pieces.push_back({ .text = target->name, .color = colors().accent });
            pieces.push_back({ .text = gap, .color = colors().accent });
            if (!care.empty()) {
                pieces.push_back({ .mark = controls::Mark::Warning });
                pieces.push_back({ .text = care, .color = colors().warning, .size = theme::FONT_SIZE_DETAIL });
                pieces.push_back({ .text = gap, .color = colors().warning });
            }
            pieces.push_back({ .text = meta, .color = colors().muted, .size = theme::FONT_SIZE_DETAIL });
        } else {
            pieces.push_back({ .text = meta, .color = colors().muted });
        }
        controls::drawTextLine(iconLeft + controls::ICON_SIZE + look().space3, right - look().space3, bar.Min.y, size, pieces);

        if (!pointed && ImGui::IsWindowHovered() && ImGui::IsMouseHoveringRect(bar.Min, bar.Max)) {
            // the bar cuts a long text, so the help line has all of it
            pointed = target ? ui::PointedRow{ .text = target->name, .help = meta + ". " + common::text(care.empty() ? "target.bar.help" : careKey(target->care) + ".help") }
                             : ui::PointedRow{ .text = common::text("target.bar"), .help = common::text(noneKey + ".help") };
        }
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, size));
        if (clear) {
            _host.run(CLEAR, {}, nullptr);
        } else if (point) {
            _host.run(POINT, {}, nullptr);
        } else if (nearby) {
            _host.openNearby();
        }
        return pointed;
    }
}
