#pragma once

#include <imgui_internal.h>

#include <span>
#include <string_view>

#include "Drawing.h"
#include "FavoriteStars.h"
#include "HelpLine.h"
#include "core/imgui/controls/Marks.h"
#include "core/imgui/controls/TextRange.h"

namespace cheats_tools::ui
{
    float slotWidth();
    ImRect slotBox(float rowRight, float top);
    // the target kind of a row's favorite star, by the row's key, for devbench and the tests to press
    inline constexpr std::string_view STAR_TARGET = "star";

    bool drawFavoriteStar(const ImRect& box, bool rowHovered, const RowFavorite& favorite, std::string_view key);
    bool takeStarPressed();
    PointedRow favoritePointed();
    // the target kind of a row's Reset button, by the row's key
    inline constexpr std::string_view RESET_TARGET = "reset";

    /**
     * What a row's Reset button did in a frame: the ray on it, and a press.
     */
    struct ResetDrawn
    {
        bool pointed = false;
        bool pressed = false;
    };

    ResetDrawn drawResetButton(const ImRect& box, bool rowHovered, std::string_view key);

    /**
     * A switch row of an action as the panel and Favorites draw it: its name, Off and On, in amber with the dot while
     * on, and the favorite star in the slot.
     */
    struct SwitchRow
    {
        std::string_view name;
        bool on = false;
        f4cf::imgui::controls::Mark mark = f4cf::imgui::controls::Mark::None;
        bool disabled = false;
        std::span<const f4cf::imgui::controls::TextRange> found;
        // the row's target key, its star's too
        std::string_view key;
        const RowFavorite* favorite = nullptr;
    };

    /**
     * What a switch row's frame did: a press on the switch, the ray on the row (disabled too), and the ray on its star.
     */
    struct SwitchDrawn
    {
        bool pressed = false;
        bool hovered = false;
        bool onStar = false;
    };

    SwitchDrawn drawSwitchRow(const SwitchRow& row);
}
