#pragma once

#include <string>
#include <string_view>

#include <imgui.h>

#include "core/imgui/controls/Marks.h"

namespace cheats_tools::ui
{
    /**
     * How a name row is drawn: its key (its ID, and its field's target), its label, the muted text of its empty field,
     * its button's text, how many UTF-8 characters the field takes, and the mark after its label.
     */
    struct NameRowSpec
    {
        std::string_view key;
        std::string_view label;
        std::string_view placeholder;
        std::string_view buttonText;
        int maxLength = 40;
        f4cf::imgui::controls::Mark mark = f4cf::imgui::controls::Mark::None;

        // dimmed, its field and button pressed by nothing, while the help line still tells it, as a row whose action cannot run now
        bool disabled = false;

        // characters the name never keeps, dropped as the edit is written (a save's '-' and '_')
        std::string_view excluded;
    };

    /**
     * What a name row drew: whether the ray is on the row, on its field, on its button, and whether the name was given
     * by the button or the keyboard's Enter.
     */
    struct NameRowDrawn
    {
        bool hovered = false;
        bool onField = false;
        bool onButton = false;
        bool given = false;
    };

    /**
     * A row that names something and makes it, as the design's "Save here" and "Bookmark here": its label, a Name field
     * on the framework's keyboard and a button in the control column, its slot empty. It keeps the name typed.
     */
    class NameRow
    {
    public:
        NameRowDrawn draw(const ImVec2& pos, const NameRowSpec& spec);

        [[nodiscard]] const std::string& name() const
        {
            return _name;
        }

        void clear()
        {
            _name.clear();
        }

    private:
        std::string _name;
        bool _wasEdited = false;
    };
}
