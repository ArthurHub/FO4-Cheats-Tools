#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "actions/Action.h"
#include "navigation/Bookmarks.h"
#include "search/Search.h"
#include "ui/ActionRows.h"
#include "ui/NameRow.h"
#include "ui/PageView.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::areas::navigation
{
    /**
     * What Navigation » Bookmarks asks of the game and the panel, which a test gives without them.
     */
    struct BookmarksHost
    {
        // the bookmarks of the file, read again at each call
        std::function<cheats_tools::navigation::BookmarksRead()> read;
        // whether a bookmark's Go can run: its place in the load order, or its plugin or place missing
        std::function<cheats_tools::navigation::BookmarkPlace(const cheats_tools::navigation::Bookmark& bookmark)> place;
        // runs an action with its params as a press on its row does, and gives the row each of its results
        std::function<void(const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult)> run;
    };

    /**
     * Navigation » Bookmarks, as the design system's BookmarksPage: Bookmark here, a Name field and Save, Go where I point, then the
     * bookmarks of the file newest first, which the panel's search narrows by name. Each is a row with its name, Remove
     * before Go and the star; one whose plugin or place is missing is disabled, Remove still pressed. The help line says
     * the place, the facing and when it was saved.
     */
    class BookmarksView : public ui::PageView
    {
    public:
        explicit BookmarksView(BookmarksHost host);

        std::optional<ui::PointedRow> draw(float width, float height) override;
        std::size_t search(const search::SearchQuery& query) override;
        void shown(bool searching) override;

        // the places in the file's bookmarks of those the list shows, in its order, as it last took them
        [[nodiscard]] const std::vector<std::size_t>& shownBookmarks() const
        {
            return _shown;
        }

        // the file's bookmarks as last read
        [[nodiscard]] const std::vector<cheats_tools::navigation::Bookmark>& bookmarks() const
        {
            return _read.bookmarks;
        }

    private:
        void refresh();
        std::vector<std::size_t> find(const search::SearchQuery& query) const;
        std::optional<ui::PointedRow> drawHere();
        std::optional<ui::PointedRow> drawGoPointed();
        std::optional<ui::PointedRow> drawBookmark(std::size_t place);
        std::string placeHelp(const cheats_tools::navigation::Bookmark& bookmark) const;

        BookmarksHost _host;
        search::SearchQuery _query;

        // the file as last read, and the places of the bookmarks the list shows, newest first, taken again as the query
        // changes, the page is shown or a run changes the file
        cheats_tools::navigation::BookmarksRead _read;
        std::vector<std::size_t> _shown;
        bool _stale = true;

        // Bookmark here, with its last result
        ui::NameRow _here;
        ui::RowResult _hereResult;

        // the last Go's or Remove's bookmark and result, its mark on the row until it is read
        ui::RowResults _results;
    };
}
