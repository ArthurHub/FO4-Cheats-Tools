#include "EditRow.h"

#include <cmath>
#include <cstdint>
#include <string>
#include <utility>

#include "Rows.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Controls.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Rows.h"

using cheats_tools::settings::MOST_DECIMALS;
using cheats_tools::settings::MOST_WHOLE;
using cheats_tools::settings::SettingValue;

namespace
{
    namespace controls = f4cf::imgui::controls;

    // how far a typed number that is not whole may go
    constexpr float MOST_DECIMAL = 1.0e9f;

    /**
     * A number setting's value as a number, none for a switch and a text.
     */
    std::optional<double> numberOf(const SettingValue& value)
    {
        if (const auto f = std::get_if<float>(&value)) {
            return *f;
        }
        if (const auto i = std::get_if<std::int32_t>(&value)) {
            return *i;
        }
        if (const auto u = std::get_if<std::uint32_t>(&value)) {
            return *u;
        }
        return std::nullopt;
    }

    /**
     * A slider's number as a value of the kind the row has.
     */
    SettingValue valueOf(const SettingValue& like, const float number)
    {
        if (std::holds_alternative<std::int32_t>(like)) {
            return static_cast<std::int32_t>(std::lround(number));
        }
        if (std::holds_alternative<std::uint32_t>(like)) {
            return static_cast<std::uint32_t>(std::llround(number));
        }
        return number;
    }

    /**
     * Off and On, for a switch setting and for a number that is one.
     */
    std::optional<bool> drawSwitch(const std::string_view name, bool on, const controls::Labelled& look)
    {
        const auto offText = common::text("row.off");
        const auto onText = common::text("row.on");
        return controls::labelledSwitcher(name, on, look, offText.c_str(), onText.c_str()) ? std::optional(on) : std::nullopt;
    }

    /**
     * A number's slider, over a range made for the value it has (rangeFor); a typed number may go past the range, and
     * have more decimals than the row shows.
     */
    std::optional<SettingValue> drawNumber(const cheats_tools::ui::EditRow& row, const double now, const controls::Labelled& look)
    {
        const double start = row.start ? numberOf(*row.start).value_or(now) : now;
        const bool decimal = std::holds_alternative<float>(row.value);
        const bool whole = !decimal || (row.wholeSteps && cheats_tools::settings::isWhole(start) && cheats_tools::settings::isWhole(now));
        const auto range = cheats_tools::settings::rangeFor(start, now, whole);
        const float most = decimal ? MOST_DECIMAL : static_cast<float>(MOST_WHOLE);
        auto number = static_cast<float>(now);
        const bool changed = controls::labelledSlider(row.name,
            number,
            { .min = range.min, .max = range.max, .step = range.step },
            { .decimals = range.decimals,
                .typedRange = controls::SliderRange{ .min = std::holds_alternative<std::uint32_t>(row.value) ? 0.0f : -most, .max = most },
                .typedDecimals = decimal ? MOST_DECIMALS : 0 },
            look);
        return changed ? std::optional(valueOf(row.value, number)) : std::nullopt;
    }

    /**
     * A text's input, and that of a whole number too large for a slider, which is written only where it is one.
     */
    std::optional<SettingValue> drawTyped(const cheats_tools::ui::EditRow& row, const controls::Labelled& look)
    {
        auto text = cheats_tools::settings::valueText(row.value);
        controls::TextOptions options{ .selectAll = true };
        if (!std::holds_alternative<std::string>(row.value)) {
            options.number = f4cf::imgui::NumberField{ .decimals = false };
        }
        return controls::labelledText(row.name, text, options, look) ? cheats_tools::settings::parseValue(row.value, text) : std::nullopt;
    }
}

namespace cheats_tools::ui
{
    /**
     * A row at the cursor, by what its value is: Off and On for a switch, a slider for a number, an input for a text,
     * and the value alone where it is read only, a text read only cut at the column. While the value is not the one it
     * started with, its slot has Reset. Amber only where asked (`amber`): a value set is not a cheat that is on.
     */
    EditDrawn drawEditRow(const EditRow& row)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const bool changed = row.amber && row.start;
        const controls::Labelled look{ .mark = row.mark,
            .tone = changed ? controls::Tone::Warning : controls::Tone::Normal,
            .found = row.found,
            .dot = changed,
            .tag = changed ? row.tag : std::string_view(),
            .slot = slotWidth(),
            .key = row.key };
        const auto now = numberOf(row.value);
        EditDrawn drawn;
        if (row.readOnly) {
            const auto on = std::get_if<bool>(&row.value);
            controls::labelledValue(row.name, on ? common::text(*on ? "row.on" : "row.off") : cheats_tools::settings::valueText(row.value), look);
        } else if (const auto on = std::get_if<bool>(&row.value)) {
            drawn.set = drawSwitch(row.name, *on, look);
        } else if (now && row.asSwitch) {
            if (const auto set = drawSwitch(row.name, *now > 0.5, look)) {
                drawn.set = valueOf(row.value, *set ? 1.0f : 0.0f);
            }
        } else if (now && (std::holds_alternative<float>(row.value) || std::fabs(*now) <= MOST_WHOLE)) {
            drawn.set = drawNumber(row, *now, look);
        } else {
            drawn.set = drawTyped(row, look);
        }
        drawn.hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
        if (row.start && !row.readOnly) {
            const auto reset = drawResetButton(slotBox(pos.x + controls::rowWidth(), pos.y), drawn.hovered, row.key);
            drawn.reset = reset.pressed;
            drawn.onReset = reset.pointed;
        }
        return drawn;
    }

    /**
     * What a row does with its change's result: one refused or failed stays with it for its mark and the help line, a
     * done one tells nothing, as the row shows the value.
     */
    RowResultHandler keepRefusal(RowResults& results, std::string key)
    {
        return [&results, key = std::move(key)](const actions::ActionResult& result) {
            if (result.isDone()) {
                results.drop(key);
            } else {
                results.set(key, result);
            }
        };
    }

    /**
     * Draws a list's row with the list's results: its mark, and what the help line tells of it, `help` and the result of
     * its last change, or on Reset the value Reset puts back. Keeps the row as the one typed in where a press on it
     * started a text input. The caller runs what was set or reset, its result kept with `keepRefusal`.
     */
    KeptEditDrawn TypedRow::draw(EditRow row, const ListRow place, RowResults& results, const std::function<std::string()>& help)
    {
        const auto before = controls::get().text().edited;
        row.mark = results.mark(row.key);
        KeptEditDrawn drawn{ drawEditRow(row) };
        keep(before, place);
        results.follow(row.key, drawn.hovered);
        if (!drawn.hovered) {
            return drawn;
        }
        if (drawn.onReset) {
            drawn.pointed =
                PointedRow{ .text = common::text("values.reset"), .help = common::formatText("values.reset.help", row.name, cheats_tools::settings::valueText(*row.start)) };
            return drawn;
        }
        PointedRow pointed{ .text = std::string(row.name), .help = help() };
        results.tell(row.key, pointed);
        drawn.pointed = std::move(pointed);
        return drawn;
    }

    /**
     * Keeps the row just drawn as the one typed in where drawing it started a text input: `before` is the input edited
     * before it was drawn.
     */
    void TypedRow::keep(const ImGuiID before, const ListRow place)
    {
        if (const auto after = controls::get().text().edited; after != 0 && after != before) {
            _field = after;
            _place = place;
        }
    }

    /**
     * The row typed in now, for the list to draw it wherever it is; none while nothing is typed.
     */
    std::optional<ListRow> TypedRow::pinned() const
    {
        return controls::get().isTextEdited(_field) ? std::optional(_place) : std::nullopt;
    }
}
