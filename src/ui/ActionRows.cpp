#include "ActionRows.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <imgui_internal.h>

#include "Drawing.h"
#include "Pages.h"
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
     * The button of a run kept with its parameters, a favorite or a recent one: its action's button text
     * (`action.<id>.button`), with the amount of its `count` where it has one ("Add 25"), else Run.
     */
    std::string runText(const actions::ActionRegistry& registry, const std::string& actionId, const actions::ParamValues& params)
    {
        const auto key = actionKey(actionId) + ".button";
        if (!common::Texts::get().has(key)) {
            return common::text("row.run");
        }
        // the defaults filled in, so a count left out says the one it runs with
        const auto filled = registry.favoriteParams(actionId, params);
        const auto values = std::get_if<actions::ParamValues>(&filled);
        const auto& given = values ? *values : params;
        const auto found = given.find(actions::COUNT_PARAM);
        const auto count = found == given.end() ? nullptr : std::get_if<int>(&found->second);
        return count ? common::formatText(key, *count) : common::text(key);
    }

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
     * Where a query matched an identifier (an editor ID, a setting's name): by its words, else in the whole of it.
     */
    std::vector<controls::TextRange> foundInIdentifier(const search::SearchQuery& query, const std::string_view id)
    {
        std::vector<controls::TextRange> ranges;
        if (!query.empty()) {
            for (const auto& range : search::matchIdentifierRanges(query, id)) {
                ranges.push_back({ .begin = range.begin, .end = range.end });
            }
        }
        return ranges.empty() ? foundIn(query, id) : ranges;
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
     * of `keyWidth`, its value beside it in the text color and a note after that in the muted one, cut where they
     * are too long, a short text of its own color at the right edge (`end`, as a condition's result), a rule under it; `PROP_ROW` tall, set in by `space3` as the design's table is. Pressed by nothing.
     * Returns whether the ray is on it.
     */
    bool drawPropLine(const std::string_view key, const std::string_view value, const float width, const std::string_view note, const float keyWidth,
        const controls::TextPiece& end)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const float height = theme::PROP_ROW;
        const float left = pos.x + look().space3;
        const float right = pos.x + width - look().space3;
        const float valueLeft = (std::min)(right, left + keyWidth + look().space3);
        ImGui::Dummy(ImVec2(width, height));
        const bool hovered = ImGui::IsItemHovered();
        if (ImGui::IsItemVisible()) {
            controls::drawText(left, valueLeft - look().space3, pos.y, height, colors().muted, key);
            const auto noteText = "  " + std::string(note);
            const std::array pieces{ controls::TextPiece{ .text = value, .color = ImGui::GetColorU32(ImGuiCol_Text) },
                controls::TextPiece{ .text = noteText, .color = colors().muted } };
            const float endLeft = end.text.empty() ? right : (std::max)(valueLeft, right - controls::textWidth(end.text));
            controls::drawTextLine(valueLeft, end.text.empty() ? right : endLeft - look().space3, pos.y, height, std::span(pieces).first(note.empty() ? 1 : 2));
            if (!end.text.empty()) {
                controls::drawTextLine(endLeft, right, pos.y, height, std::span(&end, 1));
            }
            ImGui::GetWindowDrawList()->AddLine(ImVec2(left, pos.y + height), ImVec2(right, pos.y + height), colors().rule, 1.0f);
        }
        return hovered;
    }

    /**
     * Read-only lines at the cursor as the design's table, nothing between them and a gap after, each a `row` target of
     * `key` and its place. The row pointed at, with its help.
     */
    std::optional<PointedRow> drawPropLines(const std::vector<PropLine>& lines, const std::string& key, const float width, const float keyWidth)
    {
        std::optional<PointedRow> pointed;
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
        for (std::size_t place = 0; place < lines.size(); ++place) {
            const auto& line = lines[place];
            const auto pos = ImGui::GetCursorScreenPos();
            if (drawPropLine(line.key, line.value, width, line.note, keyWidth)) {
                pointed = PointedRow{ .text = line.key.substr((std::min)(line.key.find_first_not_of(' '), line.key.size())), .help = line.help };
            }
            controls::targets().add(controls::target::ROW, std::format("{}:{}", key, place), ImRect(pos, ImVec2(pos.x + width, ImGui::GetItemRectMax().y)));
        }
        ImGui::Dummy(ImVec2(width, look().space2));
        ImGui::PopStyleVar();
        return pointed;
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
     * Keeps a row's new result, unread. A list that keeps the last result only drops the other rows'.
     */
    void RowResults::set(const std::string_view key, actions::ActionResult result)
    {
        if (_keeps == Keeps::Last) {
            std::erase_if(_results, [&](const auto& kept) {
                return kept.first != key;
            });
        }
        const auto found = _results.find(key);
        (found == _results.end() ? _results.emplace(std::string(key), RowResult{}).first : found)->second.set(std::move(result));
    }

    /**
     * What a run gives its results to, for the row of the key: each is kept as `set` keeps it. The list must outlive
     * the run, as a pending run's last result comes later.
     */
    RowResultHandler RowResults::keeper(std::string key)
    {
        return [this, key = std::move(key)](const actions::ActionResult& result) {
            set(key, result);
        };
    }

    /**
     * The mark after a row's name: its result's, None where it has none or its info mark is read.
     */
    controls::Mark RowResults::mark(const std::string_view key) const
    {
        const auto found = _results.find(key);
        return found == _results.end() ? controls::Mark::None : found->second.mark();
    }

    /**
     * The result a row keeps; null where it has none.
     */
    const actions::ActionResult* RowResults::result(const std::string_view key) const
    {
        const auto found = _results.find(key);
        return found == _results.end() || !found->second.result ? nullptr : &*found->second.result;
    }

    /**
     * Follows the ray over a row in a frame, so its info mark is read as the ray leaves it.
     */
    void RowResults::follow(const std::string_view key, const bool hovered)
    {
        if (const auto found = _results.find(key); found != _results.end()) {
            found->second.follow(hovered);
        }
    }

    /**
     * Puts a row's result, where it has one, in what the help line tells of it.
     */
    void RowResults::tell(const std::string_view key, PointedRow& row) const
    {
        if (const auto found = _results.find(key); found != _results.end()) {
            found->second.tell(row);
        }
    }

    /**
     * Drops a row's result, as a value row's once its change is done and the row shows it.
     */
    void RowResults::drop(const std::string_view key)
    {
        if (const auto found = _results.find(key); found != _results.end()) {
            _results.erase(found);
        }
    }

    /**
     * An action row with its list's results: the row's mark is its result's, read as the ray leaves the row, and what
     * the help line tells is returned with what was drawn: the star's line while the ray is on its star, else the
     * row's name, its help, asked only then, and its result. The caller runs the press, and gives the run the
     * results' `keeper` of the row's key.
     */
    KeptRowDrawn drawActionRow(const ImVec2& pos, ActionRowSpec spec, std::size_t& stop, RowResults& results, const RowHelp& help)
    {
        spec.mark = results.mark(spec.key);
        KeptRowDrawn drawn{ drawActionRow(pos, spec, stop) };
        results.follow(spec.key, drawn.hovered);
        if (drawn.onStar) {
            drawn.pointed = favoritePointed();
        } else if (drawn.hovered) {
            PointedRow pointed{ .text = std::string(spec.label), .help = help ? help(drawn) : std::string() };
            results.tell(spec.key, pointed);
            drawn.pointed = std::move(pointed);
        }
        return drawn;
    }

    /**
     * A switch row with its list's results, as the action row with them: its mark, and what the help line tells of it.
     */
    KeptSwitchDrawn drawSwitchRow(SwitchRow row, RowResults& results, const SwitchHelp& help)
    {
        row.mark = results.mark(row.key);
        KeptSwitchDrawn drawn{ drawSwitchRow(row) };
        results.follow(row.key, drawn.hovered);
        if (drawn.onStar) {
            drawn.pointed = favoritePointed();
        } else if (drawn.hovered) {
            PointedRow pointed{ .text = std::string(row.name), .help = help ? help() : std::string() };
            results.tell(row.key, pointed);
            drawn.pointed = std::move(pointed);
        }
        return drawn;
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
