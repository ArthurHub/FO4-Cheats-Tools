#include "Navigation.h"

namespace cheats_tools::ui
{
    bool Navigation::openFrontPage()
    {
        return select({});
    }

    /**
     * Opens an area's first page. A place out of the list changes nothing.
     */
    bool Navigation::openArea(const std::vector<Area>& areas, const std::size_t area)
    {
        return openPage(areas, area, 0);
    }

    /**
     * Opens a page of an area. A place out of the list changes nothing.
     */
    bool Navigation::openPage(const std::vector<Area>& areas, const std::size_t area, const std::size_t page)
    {
        if (area >= areas.size() || page >= areas[area].pages.size()) {
            return false;
        }
        return select({ .area = area, .page = page });
    }

    /**
     * Opens a page under the page shown; none under the front page. Opening one while one is open changes nothing: the
     * caller replaces what it shows.
     */
    bool Navigation::openChild()
    {
        if (_selection.isFrontPage()) {
            return false;
        }
        return select({ .area = _selection.area, .page = _selection.page, .child = true });
    }

    /**
     * One step back: a page under a page to its page, a page to its area's first page, an area's first page to the
     * front page. Returns false on the front page, where Back closes the panel, which is the caller's to do.
     */
    bool Navigation::back()
    {
        if (_selection.isFrontPage()) {
            return false;
        }
        if (_selection.child) {
            _selection.child = false;
        } else if (_selection.page > 0) {
            _selection.page = 0;
        } else {
            _selection = {};
        }
        return true;
    }

    /**
     * Keeps the selection in the list after the areas changed: one whose area or page is gone is the front page.
     */
    void Navigation::fit(const std::vector<Area>& areas)
    {
        if (_selection.area && (*_selection.area >= areas.size() || _selection.page >= areas[*_selection.area].pages.size())) {
            _selection = {};
        }
    }

    bool Navigation::select(const Selection selection)
    {
        if (selection == _selection) {
            return false;
        }
        _selection = selection;
        return true;
    }
}
