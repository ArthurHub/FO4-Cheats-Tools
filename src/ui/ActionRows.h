#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>

#include "FavoriteStars.h"
#include "HelpLine.h"
#include "actions/Action.h"
#include "core/imgui/controls/Controls.h"
#include "core/imgui/controls/Marks.h"
#include "core/imgui/controls/Text.h"
#include "core/imgui/controls/TextRange.h"
#include "search/Search.h"

namespace cheats_tools::ui
{
    namespace controls = f4cf::imgui::controls;

    std::vector<controls::TextRange> foundIn(const search::SearchQuery& query, std::string_view name);
    void drawMutedText(const std::string& text, float width);
    bool drawPropLine(std::string_view key, std::string_view value, float width);
    bool drawFoldingHeading(const std::string& title, const std::string& id, bool& folded, const std::string& countText, float width, bool dotted = false);
    void drawText(const std::string& text, float width);
    void drawTextPieces(std::span<const controls::TextPiece> pieces, float width);

    /**
     * The last result of an action row: its mark after the row's name, the framework's `ResultMark` (the info mark until
     * it is read, a warning or an error until the next), and its text in the help line.
     */
    struct RowResult
    {
        std::optional<actions::ActionResult> result;

        void set(actions::ActionResult value);
        void tell(PointedRow& row) const;

        void follow(const bool hovered)
        {
            _mark.follow(hovered);
        }

        [[nodiscard]] controls::Mark mark() const
        {
            return _mark.mark();
        }

    private:
        controls::ResultMark _mark;
    };

    /**
     * What an action row drew: whether the ray is on it, on its favorite star, on its second button, the amount a press
     * on its button runs the action with, whether its second button was pressed, and whether its exact amount is typed,
     * while its row is drawn wherever it is.
     */
    struct ActionRowDrawn
    {
        bool hovered = false;
        bool onStar = false;
        bool onSecond = false;
        std::optional<int> pressed;
        bool second = false;
        bool typing = false;
    };

    /**
     * How an action row is drawn: its target key and name, its amount's stops (none for a plain button), the button's
     * text for an amount and its tone, whether it can run, whether a long press types an exact amount, the amber dot
     * while changed and the mark after its name, what of its name a search found, a tag after its name, a second
     * button's text before a plain button (none where empty), whether that button stays enabled on a disabled row,
     * whether only the main button is disabled (the row's name, second button and star enabled, as Attach on the mod
     * attached now) or only the second (Stop beside Start on a quest that does not run), whether a plain button's row is pressed anywhere or only on the button, a muted detail before its
     * buttons (a save's time beside its Load), and what its slot's star keeps: the
     * action and the parameters the row runs with now, the slot left empty with none (a Remove, a destructive row).
     */
    struct ActionRowSpec
    {
        std::string_view key;
        std::string_view label;
        std::span<const int> stops;
        std::function<std::string(int amount)> buttonText;
        controls::Tone tone = controls::Tone::Normal;
        bool enabled = true;
        bool exactAmount = false;
        bool dot = false;
        controls::Mark mark = controls::Mark::None;
        std::span<const controls::TextRange> found = {};
        std::string_view tag;
        std::string_view secondText;
        bool secondWhileDisabled = false;
        bool mainDisabled = false;
        bool secondDisabled = false;
        bool wholeRow = true;
        std::string_view detail;
        const RowFavorite* favorite = nullptr;
    };

    ActionRowDrawn drawActionRow(const ImVec2& pos, const ActionRowSpec& spec, std::size_t& stop);
}
