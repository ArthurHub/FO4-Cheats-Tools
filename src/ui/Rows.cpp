#include "Rows.h"

#include <utility>

#include <imgui_internal.h>

#include "core/common/Texts.h"
#include "core/imgui/controls/Frames.h"
#include "core/imgui/controls/Icons.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"

namespace
{
    // the star under the ray as it was last drawn, whether it is filled, and the last press's result while the ray stays
    // on its star, for the help line
    struct PointedStar
    {
        std::string key;
        bool kept = false;
        std::string pressedKey;
        std::string result;
    };

    PointedStar g_pointedStar;

    // a star was pressed in the frame being drawn, for the panel's pulse
    bool g_starPressed = false;
}

namespace cheats_tools::ui
{
    /**
     * The room at a row's right for its slot, as the design's control column has it: the gap before it and a control's
     * height. It holds Reset or the favorite star, and is kept where a row has neither, so the controls line up.
     */
    float slotWidth()
    {
        return ui::look().controlHeight + ui::look().space2;
    }

    /**
     * The slot's box at a row's right edge, a control's height square.
     */
    ImRect slotBox(const float rowRight, const float top)
    {
        return controls::controlBox(rowRight - ui::look().controlHeight, top, ui::look().controlHeight);
    }

    /**
     * A row's favorite star in its slot, in a button's frame, a `star` target by the row's key: filled while a favorite
     * has the row's parameters now, an outline muted, or in the accent under the ray. A press, started and ended on it,
     * keeps the favorite or removes it (FavoriteStars::toggle). Without the stars, as in a test that gives none, it is
     * hollow and does nothing. Returns whether the ray is on it.
     */
    bool drawFavoriteStar(const ImRect& box, const bool rowHovered, const RowFavorite& favorite, const std::string_view key)
    {
        const auto& io = ImGui::GetIO();
        const bool pointed = rowHovered && box.Contains(io.MousePos);
        const auto stars = favoriteStars();
        if (stars && pointed && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && box.Contains(io.MouseClickedPos[ImGuiMouseButton_Left])) {
            const auto result = stars->toggle(favorite);
            g_pointedStar.pressedKey = std::string(key);
            g_pointedStar.result = result.message;
            g_starPressed = true;
        }
        const bool kept = stars && stars->isKept(favorite);
        controls::drawButtonFrame(box, pointed, pointed && ImGui::IsMouseDown(ImGuiMouseButton_Left));
        controls::drawIcon(kept ? controls::Icon::StarFilled : controls::Icon::Star, box.GetCenter(), kept || pointed ? colors().accent : colors().muted);
        controls::targets().add(STAR_TARGET, key, box);
        if (pointed) {
            g_pointedStar.key = std::string(key);
            g_pointedStar.kept = kept;
        } else if (g_pointedStar.pressedKey == key) {
            g_pointedStar.pressedKey.clear();
        }
        return pointed;
    }

    /**
     * Whether a star was pressed since the last ask, so the panel gives the hand its pulse as for any press.
     */
    bool takeStarPressed()
    {
        return std::exchange(g_starPressed, false);
    }

    /**
     * What the help line says while the ray is on a favorite star: the last press's result while the ray stays on it,
     * else what a press does, as the star is filled or not.
     */
    PointedRow favoritePointed()
    {
        const auto& star = g_pointedStar;
        const auto help = star.pressedKey == star.key && !star.result.empty() ? star.result : common::text(star.kept ? "row.favorite.helpKept" : "row.favorite.help");
        return { .text = common::text("row.favorite"), .help = help };
    }

    /**
     * A row's Reset button in its slot, for a value that is not the one it goes back to: a `reset` target by the row's
     * key, pressed by a press that starts and ends on it, with its pulse.
     */
    ResetDrawn drawResetButton(const ImRect& box, const bool rowHovered, const std::string_view key)
    {
        const auto& io = ImGui::GetIO();
        const bool pointed = rowHovered && box.Contains(io.MousePos);
        const bool pressed = pointed && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && box.Contains(io.MouseClickedPos[ImGuiMouseButton_Left]);
        if (pressed) {
            controls::get().pulse();
        }
        controls::drawButtonFrame(box, pointed, pointed && ImGui::IsMouseDown(ImGuiMouseButton_Left));
        controls::drawResetIcon(box.GetCenter());
        controls::targets().add(RESET_TARGET, key, box);
        return { .pointed = pointed, .pressed = pressed };
    }

    /**
     * Draws a switch row at the cursor, in the content's row width, its star in the slot where it has a favorite.
     */
    SwitchDrawn drawSwitchRow(const SwitchRow& row)
    {
        namespace controls = f4cf::imgui::controls;
        const auto rowPos = ImGui::GetCursorScreenPos();
        bool flipped = row.on;
        const auto offText = common::text("row.off");
        const auto onText = common::text("row.on");
        SwitchDrawn drawn;
        drawn.pressed = controls::labelledSwitcher(row.name,
            flipped,
            { .mark = row.mark,
                .tone = row.on ? controls::Tone::Warning : controls::Tone::Normal,
                .disabled = row.disabled,
                .found = row.found,
                .dot = row.on,
                .slot = slotWidth(),
                .key = row.key },
            offText.c_str(),
            onText.c_str());
        drawn.hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
        if (row.favorite) {
            drawn.onStar = drawFavoriteStar(slotBox(rowPos.x + controls::rowWidth(), rowPos.y), drawn.hovered, *row.favorite, row.key);
        }
        return drawn;
    }
}
