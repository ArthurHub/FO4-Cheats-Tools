#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "actions/Action.h"
#include "actions/ActionRegistry.h"
#include "core/common/Texts.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::ui
{
    class PageView;

    /**
     * How a page's row runs its action. A switch is a temporary action that takes a bool `on` and tells `isOn`: the row
     * shows it and a press flips it. An action row runs its action with the defaults of its parameters, or with `count`
     * from its amount's stops where it has them. A value row is a slider over the action's `readValue`, which runs it
     * with `value` as the slider is let go or stepped; a temporary one is in amber, with the dot, while it is on.
     */
    enum class RowKind : std::uint8_t
    {
        Switch,
        Action,
        Value,
    };

    /**
     * The kind of row an action draws as: a switch (`actions::isSwitch`) a switch, one that reads its value
     * (`readValue`) a value row, a temporary value too, any other an action row.
     */
    inline RowKind rowKindOf(const actions::Action& action)
    {
        if (actions::isSwitch(action)) {
            return RowKind::Switch;
        }
        return action.readValue ? RowKind::Value : RowKind::Action;
    }

    /**
     * A row of a page, by the id of the action it runs, drawn as the kind its action is (`rowKindOf`). A row whose action
     * is not registered is left out. A row with a
     * section starts that section's heading where the row before it is in another, so a section's rows go together.
     */
    struct PageRow
    {
        std::string actionId;
        std::string section;
        // an action row's amounts, which it runs its action's `count` with; none for a plain button
        std::vector<int> stops;
        // a muted text under the row, as what the rows above add up to, read each frame; none where empty
        std::function<std::string()> note;
        // drawn under the row, after its note, in the rows' width, as a legend of what the rows draw
        std::function<void(float width)> below;
        // the switch a value row belongs to, as a cheat's magnitude under it: the row is in amber while that switch is
        // on, and its section's count leaves it out; none for a row of its own
        std::string under;
    };

    /**
     * A page of an area: its id, unique in its area, its own view where it has one, and its rows in order under it.
     * `viewActions` names the actions its view draws that can be on (World » Weather's Hold), which the panel sees in no
     * row: the area list's dot and On now's place count them as the page's. With `foldingSections`, each section's
     * heading folds it, with its count, and the sections `openAtFirst` names are the only ones open at first. `pinned` is
     * drawn above all of it, a control high, and does not scroll with it, as the target bar of a page that acts on the pick.
     */
    struct Page
    {
        std::string id;
        std::vector<PageRow> rows;
        std::shared_ptr<PageView> view;
        std::vector<std::string> viewActions;
        bool foldingSections = false;
        std::vector<std::string> openAtFirst;
        std::shared_ptr<PageView> pinned;
    };

    /**
     * Whether a page holds an action: a row of it runs the action, or its view names it among `viewActions`.
     */
    inline bool pageHolds(const Page& page, const std::string_view actionId)
    {
        return std::ranges::any_of(page.rows, [&](const PageRow& row) {
            return row.actionId == actionId;
        }) || std::ranges::find(page.viewActions, actionId) != page.viewActions.end();
    }

    /**
     * An area of the area list, with its pages in order. An area or page not built yet is not in the
     * list at all, so every area has at least one page. An area of one page (Favorites) is itself the page: no arrow
     * and no page crumb. Any other area keeps its arrow and page crumb with only one page.
     */
    struct Area
    {
        std::string id;
        std::vector<Page> pages;
        bool onePage = false;
    };

    // The keys of the panel's strings for an area, a page and an action: the name, and the help after `.help`
    inline std::string areaKey(const Area& area)
    {
        return "area." + area.id;
    }

    inline std::string pageKey(const Area& area, const Page& page)
    {
        return "page." + area.id + "." + page.id;
    }

    // a page's section heading, "page.player.cheats.survival"
    inline std::string sectionKey(const Area& area, const Page& page, const std::string& section)
    {
        return pageKey(area, page) + "." + section;
    }

    inline std::string actionKey(const std::string& actionId)
    {
        return "action." + actionId;
    }

    /**
     * An action's name as the panel shows it: its text by key, else its id, for an action a string file lacks.
     */
    inline std::string actionName(const std::string& actionId)
    {
        const auto key = actionKey(actionId);
        return f4cf::common::Texts::get().has(key) ? f4cf::common::text(key) : actionId;
    }
}
