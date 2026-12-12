#include "ActionRows.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <imgui_internal.h>

#include "Drawing.h"
#include "Rows.h"
#include "Theme.h"
#include "core/imgui/controls/Choices.h"
#include "core/imgui/controls/Frames.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"
#include "core/imgui/controls/Text.h"

namespace cheats_tools::ui
{
    /**
     * Where a query matched a name, as the framework's controls underline it. None without a query.
     */
    std::vector<controls::TextRange> foundIn(const search::SearchQuery& query, const std::string_view name)
    {
        std::vector<controls::TextRange> ranges;
        if (!query.empty()) {
            for (const auto& range : search::matchRanges(query, name)) {
                ranges.push_back({ .begin = range.begin, .end = range.end });
            }
        }
        return ranges;
    }

    /**
     * Pieces of text, each in its own color, at the cursor, wrapped to the width and set in as a row's text is, as a
     * legend of colors.
     */
    void drawTextPieces(const std::span<const controls::TextPiece> pieces, const float width)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const float height =
            controls::drawWrappedText(pieces, controls::TextAlign::Left, ImVec2(pos.x + controls::headingTextInset(), pos.y), width - controls::headingTextInset());
        ImGui::Dummy(ImVec2(width, height));
    }

    /**
     * A text in a color at the cursor, wrapped to the width and set in as a row's text is.
     */
    static void drawTextIn(const std::string& text, const float width, const ImU32 color)
    {
        const std::array pieces{ controls::TextPiece{ .text = text, .color = color } };
        drawTextPieces(pieces, width);
    }

    /**
     * A text in the muted color at the cursor, wrapped as a row's text is, as an empty list's line or a file's error.
     */
    void drawMutedText(const std::string& text, const float width)
    {
        drawTextIn(text, width, colors().muted);
    }

    /**
     * A read-only line of an inspection at the cursor, as the design's `prop-row`: its key in the muted color in a column
     * of `PROP_KEY_WIDTH`, its value beside it in the text color, cut where it is too long, a rule under it; `PROP_ROW`
     * tall, set in by `space3` as the design's table is. Pressed by nothing. Returns whether the ray is on it.
     */
    bool drawPropLine(const std::string_view key, const std::string_view value, const float width)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const float height = theme::PROP_ROW;
        const float left = pos.x + look().space3;
        const float right = pos.x + width - look().space3;
        const float valueLeft = (std::min)(right, left + theme::PROP_KEY_WIDTH + look().space3);
        ImGui::Dummy(ImVec2(width, height));
        const bool hovered = ImGui::IsItemHovered();
        if (ImGui::IsItemVisible()) {
            controls::drawText(left, valueLeft - look().space3, pos.y, height, colors().muted, key);
            controls::drawText(valueLeft, right, pos.y, height, ImGui::GetColorU32(ImGuiCol_Text), value);
            ImGui::GetWindowDrawList()->AddLine(ImVec2(left, pos.y + height), ImVec2(right, pos.y + height), colors().rule, 1.0f);
        }
        return hovered;
    }

    /**
     * A folding heading of a view at the cursor, as a page's section: its title, its count muted at its right, with the
     * amber dot while folded with a switch on (`dotted`), folded or open by a press (the `section:<id>` target). Returns
     * whether the ray is on it, for the view's help line.
     */
    bool drawFoldingHeading(const std::string& title, const std::string& id, bool& folded, const std::string& countText, const float width, const bool dotted)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const auto row = controls::addFoldingRow(("##" + id).c_str(), folded);
        if (row.pressed) {
            controls::get().pulse();
        }
        if (row.shown) {
            const std::array counts{
                controls::MarkedCount{ .mark = folded && dotted ? controls::CountMark::Dot : controls::CountMark::None, .text = countText, .color = colors().muted }
            };
            controls::drawFoldingHeading(title, pos, width, folded, counts);
            controls::targets().add(controls::target::ROW, "section:" + id, ImRect(pos, ImVec2(pos.x + width, pos.y + look().controlHeight)));
        }
        return row.pointed;
    }

    /**
     * A text in the rows' color at the cursor, wrapped as a row's text is, as the front page's line for a section with
     * nothing in it.
     */
    void drawText(const std::string& text, const float width)
    {
        drawTextIn(text, width, colors().accent);
    }

    /**
     * Keeps a new result, unread, with its mark: the info mark for one done or pending, the warning for one refused and
     * the error for one failed.
     */
    void RowResult::set(actions::ActionResult value)
    {
        result = std::move(value);
        switch (result->status) {
        case actions::ResultStatus::Done:
        case actions::ResultStatus::Pending:
            _mark.set(controls::Mark::Info);
            break;
        case actions::ResultStatus::Refused:
            _mark.set(controls::Mark::Warning);
            break;
        default:
            _mark.set(controls::Mark::Error);
            break;
        }
    }

    /**
     * Puts the result's text and status in what the help line tells of the row.
     */
    void RowResult::tell(PointedRow& row) const
    {
        if (result) {
            row.result = result->message;
            row.status = result->status;
        }
    }

    /**
     * An action row at a place, as the design system's ActionRow: the framework's `labelledAction` (the amount control
     * or a plain button in the value box's place, a long press typing an exact amount where asked, the amber dot while
     * changed, a tag after its name, a second button) with the favorite star in its slot, which keeps what the row runs
     * now (drawFavoriteStar), or the slot left empty so the controls line up.
     * `stop` is the slider's place among the stops. Disabled, it draws dimmed and runs nothing, and the help line still
     * tells it.
     */
    ActionRowDrawn drawActionRow(const ImVec2& pos, const ActionRowSpec& spec, std::size_t& stop)
    {
        ActionRowDrawn drawn;
        ImGui::SetCursorScreenPos(pos);
        // read at the row's place, as a row set in is narrower; the cursor leaves it once the row is drawn
        const float width = controls::rowWidth();
        const auto pressed = controls::labelledAction(spec.label,
            stop,
            { .stops = spec.stops,
                .buttonText = spec.buttonText,
                .exact = spec.exactAmount,
                .secondText = spec.secondText,
                .wholeRow = spec.wholeRow,
                .secondWhileDisabled = spec.secondWhileDisabled,
                .mainDisabled = spec.mainDisabled,
                .secondDisabled = spec.secondDisabled,
                .detail = spec.detail },
            { .mark = spec.mark, .tone = spec.tone, .disabled = !spec.enabled, .found = spec.found, .dot = spec.dot, .tag = spec.tag, .slot = slotWidth(), .key = spec.key });
        drawn.hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
        drawn.pressed = pressed.amount;
        drawn.second = pressed.second;
        drawn.onSecond = pressed.onSecond;
        drawn.typing = pressed.typing;
        if (spec.favorite) {
            drawn.onStar = drawFavoriteStar(slotBox(pos.x + width, pos.y), drawn.hovered, *spec.favorite, spec.key);
        }
        return drawn;
    }
}
