#pragma once

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <imgui.h>

#include "ActionRows.h"
#include "SectionedList.h"
#include "core/imgui/controls/Marks.h"
#include "settings/SettingValues.h"

namespace cheats_tools::ui
{
    /**
     * A row of a value the player edits, as a global, a setting or an item's stat, as a view gives it for a frame: its
     * target key and name, what of the name the search found, its value now and the one Reset puts back, where it is another.
     */
    struct EditRow
    {
        std::string_view key;
        std::string_view name;
        std::span<const controls::TextRange> found;
        controls::Mark mark = controls::Mark::None;
        cheats_tools::settings::SettingValue value;
        std::optional<cheats_tools::settings::SettingValue> start;
        // a value the panel only shows
        bool readOnly = false;
        // a number that is 0 or 1, edited as Off and On
        bool asSwitch = false;
        // a decimal number edited in whole steps while it has no decimals, as a counter
        bool wholeSteps = false;
        // a change the mod takes back, as a cheat: the row is in amber with the dot while it is changed, and its tag has
        // the value from before
        bool amber = false;
        std::string_view tag;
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
     * What a row drawn with its list's results did: with it, what the help line has where the ray is on it.
     */
    struct KeptEditDrawn : EditDrawn
    {
        std::optional<PointedRow> pointed;
    };

    /**
     * The row of a list whose text or number is typed, which is drawn wherever the list is scrolled, as a text input
     * lasts only while it is drawn.
     */
    class TypedRow
    {
    public:
        KeptEditDrawn draw(EditRow row, ListRow place, RowResults& results, const std::function<std::string()>& help);
        void keep(ImGuiID before, ListRow place);
        [[nodiscard]] std::optional<ListRow> pinned() const;

    private:
        ImGuiID _field = 0;
        ListRow _place;
    };

    EditDrawn drawEditRow(const EditRow& row);
    RowResultHandler keepRefusal(RowResults& results, std::string key);
}
