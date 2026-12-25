// The design system's tokens (docs/design/design-system/tokens.json) for the C++ that draws the panel, kept by hand:
// copied from Mods Config FO4 VR's generated Theme.h, with this mod's sizes. A token changed there changes here, and in
// the framework's default imgui::Theme, which is these tokens and which the panel is drawn in.
#pragma once

#include <imgui.h>

// clang-format off
namespace cheats_tools::theme
{
    // Colors, as ImU32 for ImDrawList. ImGui::ColorConvertU32ToFloat4 makes the ImVec4 an ImGuiStyle takes.
    namespace color
    {
        constexpr ImU32 GLASS        = IM_COL32( 15,  15,  15, 217); // Background of the panel (UIPanelStyle.background, alpha 217 = 0.85)
        constexpr ImU32 GLASS_WIDGET = IM_COL32( 15,  15,  15, 166); // Exact F4CF_PANEL_STYLE / F4CF_BUTTON_STYLE background
        constexpr ImU32 POPUP        = IM_COL32( 11,  18,  14, 245); // ImGuiCol_PopupBg: dropdown lists and the confirmation dialog, nearly opaque so the rows under them do not show through
        constexpr ImU32 SCRIM        = IM_COL32(  5,   8,   6, 140); // ImGuiCol_ModalWindowDimBg: dims the panel behind a confirmation dialog
        constexpr ImU32 PLATE        = IM_COL32( 10, 250, 120,  15); // Green at 6%: the navigation pane, so it reads as a fixed region
        constexpr ImU32 TRACK        = IM_COL32( 10, 250, 120,  26); // Green at 10%: ImGuiCol_FrameBg
        constexpr ImU32 HOVER        = IM_COL32( 10, 250, 120,  31); // Green at 12%: a row or control under the ray (ImGuiCol_HeaderHovered, ButtonHovered, FrameBgHovered)
        constexpr ImU32 PRESSED      = IM_COL32( 10, 250, 120,  51); // Green at 20%: trigger held on a control (ImGuiCol_HeaderActive, ButtonActive, FrameBgActive)
        constexpr ImU32 RULE         = IM_COL32( 10, 250, 120, 102); // Green at 40%: section rules and separators (ImGuiCol_Separator)
        constexpr ImU32 FRAME_BORDER = IM_COL32( 10, 250, 120, 140); // Green at 55%: ImGuiCol_Border
        constexpr ImU32 GREEN        = IM_COL32( 10, 250, 120, 255); // The house color, rgb 10,250,120, from F4CF_PANEL_STYLE
        constexpr ImU32 GREEN_MUTED  = IM_COL32(159, 224, 187, 255); // Secondary text: help, page help, units, counts, the session status (ImGuiCol_TextDisabled)
        constexpr ImU32 GLOW         = IM_COL32(196, 255, 220, 255); // The pressed outline and the slider grab while dragging (ImGuiCol_SliderGrabActive)
        constexpr ImU32 ON_GREEN     = IM_COL32(  4,  23,  12, 255); // Text and drawn icons on a solid green fill: the selected tree row, the selected half of a toggle, the current option
        constexpr ImU32 AMBER        = IM_COL32(255, 191,  51, 255); // What the mod changed, which Reset puts back
        constexpr ImU32 ON_AMBER     = IM_COL32( 31,  20,   0, 255); // Text on an amber fill, if one is ever needed
        constexpr ImU32 RED          = IM_COL32(255, 149, 133, 255); // Destructive and failed: a failed result in the help line, a destructive action's button
        constexpr ImU32 ON_RED       = IM_COL32( 36,   8,   5, 255); // The "!" inside the drawn warning triangle, which is filled red
        constexpr ImU32 ACCENT       = IM_COL32( 95, 212, 255, 255); // What the ray picked: the target bar's pick, outlined in the panel and in the world
        constexpr ImU32 DISABLED     = IM_COL32( 10, 250, 120, 102); // Text and outlines of a disabled row or control, which is ImGui's DisabledAlpha 0.4 applied to green
        constexpr ImU32 RAY          = IM_COL32(190, 255, 190, 200); // The pointer ray: cRayColor = { rgb = [190, 255, 190], alpha = 200 } as Mods Config FO4 VR's pointer has it
        constexpr ImU32 MARK         = IM_COL32(215, 255, 215, 180); // The mark where the ray meets the panel: cMarkColor = { rgb = [215, 255, 215], alpha = 180 }
        constexpr ImU32 MARK_BORDER  = IM_COL32(215, 255, 215, 100); // The border of the mark: cMarkBorderColor = { rgb = [215, 255, 215], alpha = 100 }
    }

    // Spacing, in the panel's layout px: 48 px is one vrui unit.
    constexpr float SPACE_1           = 4.0f;     // TouchExtraPadding on each side: widens hit boxes into the item gap without moving anything
    constexpr float SPACE_2           = 8.0f;     // ItemSpacing.y and ItemInnerSpacing: between rows, between a control's parts
    constexpr float SPACE_3           = 12.0f;    // FramePadding.y and ItemSpacing.x
    constexpr float SPACE_4           = 16.0f;    // FramePadding.x, WindowPadding of the content pane and of popups, the gap between the navigation and content panes, a level of the tree, as a page...
    constexpr float SPACE_6           = 24.0f;    // The row gutter that holds the pending dot or the warning mark; space above a section heading
    constexpr float SPACE_8           = 32.0f;    // IndentSpacing: a level of the content, as a section in a section
    constexpr float SPACE_12          = 48.0f;    // One vrui unit

    // Corner radii, in layout px.
    constexpr float RADIUS_PANEL      = 24.0f;    // The panel's corner, cornerRadiusUnits 0.5
    constexpr float RADIUS_WIDGET     = 9.6f;     // F4CF_BUTTON_STYLE cornerRadiusUnits 0.2: the vrui wrist buttons
    constexpr float RADIUS_POPUP      = 8.0f;     // PopupRounding, ChildRounding, WindowRounding of the dialog
    constexpr float RADIUS_FRAME      = 4.0f;     // FrameRounding and ScrollbarRounding: controls, buttons, rows
    constexpr float RADIUS_GRAB       = 2.0f;     // GrabRounding: the slider grab

    // Sizes, in layout px.
    constexpr float PANEL_WIDTH       = 1152.0f;  // Panel canvas width: PANEL_WIDTH 24 units
    constexpr float PANEL_HEIGHT      = 720.0f;   // Panel canvas height: PANEL_HEIGHT 15 units
    constexpr float PANEL_PADDING     = 14.4f;    // UIPadding::all(0.3): the canvas inset inside the panel's border
    constexpr float CONTROL_HEIGHT    = 48.0f;    // Every pressable control and row, drawn at this height: not ImGui's frame height
    constexpr float ROW_PITCH         = 56.0f;    // Control height plus ItemSpacing.y: the distance from one setting row to the next
    constexpr float TITLEBAR_HEIGHT   = 64.0f;    // The panel's title bar
    constexpr float FOOTER_HEIGHT     = 72.0f;    // The footer: the help line, two t-body lines or three t-detail lines
    constexpr float NAV_WIDTH         = 240.0f;   // The area list (5 units): the same place and width on every page
    constexpr float CONTROL_WIDTH     = 448.0f;   // The right-hand control column of a setting row
    constexpr float VALUE_WIDTH       = 104.0f;   // The value box of a slider or stepper: room for -1000.00 in t-body
    constexpr float GRAB_WIDTH        = 20.0f;    // GrabMinSize: the slider grab, 20 x 40
    constexpr float SCROLLBAR_SIZE    = 16.0f;    // ScrollbarSize
    constexpr float TOGGLE_CELL       = 88.0f;    // A cell of the on and off switcher
    constexpr float PROP_ROW          = 32.0f;    // A read-only line of an inspection, which is not pressed
    constexpr float PROP_KEY_WIDTH    = 200.0f;   // The key column of an inspection
    constexpr float PROP_KEY_WIDE     = 320.0f;   // The key column where the keys are names of code, as a script's variables

    // Border widths, in layout px.
    constexpr float BORDER_PANEL      = 3.84f;    // The panel's edge: borderThicknessUnits 0.08, in green
    constexpr float BORDER_FRAME      = 2.0f;     // FrameBorderSize, PopupBorderSize, SeparatorTextBorderSize, the hover outline and the focus ring
    constexpr float BORDER_WIDGET     = 2.4f;     // F4CF_BUTTON_STYLE borderThicknessUnits 0.05 on the wrist buttons

    // Opacity.
    constexpr float OPACITY_DISABLED  = 0.4f;     // ImGuiStyle.DisabledAlpha, applied by BeginDisabled to a whole row
    constexpr float OPACITY_OTHER_RAY = 0.3f;     // The ray of the hand that does not own the pointer, drawn by the framework with no mark

    // Font sizes for ImGui::PushFont(nullptr, size) around the call, and PopFont after it. t-body is the canvas font's.
    constexpr float FONT_SIZE_TITLE   = 26.0f;      // 26 px
    constexpr float FONT_SIZE_BODY    = 21.0f;      // 21 px
    constexpr float FONT_SIZE_DETAIL  = 18.0f;      // 18 px
}

// clang-format on
