#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <imgui.h>

#include "core/imgui/controls/Marks.h"
#include "settings/SettingValues.h"
#include "ui/ActionRows.h"
#include "ui/SectionedList.h"

namespace cheats_tools::areas::developer::settings
{
    /**
     * A row of a global or a setting as a view gives it for a frame: its target key and name, what of the name the
     * search found, its value now and the one Reset puts back, where it is another.
     */
    struct EditRow
    {
        std::string_view key;
        std::string_view name;
        std::span<const ui::controls::TextRange> found;
        ui::controls::Mark mark = ui::controls::Mark::None;
        cheats_tools::settings::SettingValue value;
        std::optional<cheats_tools::settings::SettingValue> start;
        // a value the panel only shows
        bool readOnly = false;
        // a number that is 0 or 1, edited as Off and On
        bool asSwitch = false;
        // a decimal number edited in whole steps while it has no decimals, as a counter
        bool wholeSteps = false;
    };

    /**
     * What a row did in a frame: the value it was given, a press on its Reset, and whether the ray is on it, or on its
     * Reset.
     */
    struct EditDrawn
    {
        std::optional<cheats_tools::settings::SettingValue> set;
        bool reset = false;
        bool hovered = false;
        bool onReset = false;
    };

    /**
     * The row of a list whose text or number is typed, which is drawn wherever the list is scrolled, as a text input
     * lasts only while it is drawn.
     */
    class TypedRow
    {
    public:
        EditDrawn draw(const EditRow& row, ui::ListRow place);
        [[nodiscard]] std::optional<ui::ListRow> pinned() const;

    private:
        ImGuiID _field = 0;
        ui::ListRow _place;
    };

    EditDrawn drawEditRow(const EditRow& row);
    ui::RowResultHandler keepRefusal(ui::RowResults& results, std::string key);
}
