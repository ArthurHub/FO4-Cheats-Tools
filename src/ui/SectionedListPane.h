#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>

#include <imgui.h>

#include "HelpLine.h"
#include "SectionedList.h"

namespace cheats_tools::ui
{
    /**
     * What a view gives the pane its sectioned list is drawn in.
     */
    struct ListPane
    {
        // the pane's ImGui id
        const char* id = "ListRows";
        ImVec2 size;
        // the start of a heading's help line keys, `<help>.help` and `<help>.helpFolded`, each a plural of the count
        std::string headingHelp;
        // the muted text with no section: the list not read yet, nothing in it, or nothing the search finds
        std::string empty;
        // a block at the pane's top, scrolling with the list, as tall as given; drawn at the left and top given
        float leadHeight = 0.0f;
        std::function<std::optional<PointedRow>(float left, float top)> lead;
        // the row drawn wherever it is
        std::optional<ListRow> pinned;
        // draws a section's row at the cursor, in the width given
        std::function<std::optional<PointedRow>(std::size_t section, std::size_t row, float width)> drawRow;
    };

    std::optional<PointedRow> drawSectionedList(SectionedList& list, const ListPane& pane);
}
