#include "BookmarksView.h"

#include <ctime>
#include <format>
#include <utility>

#include "NavigationActions.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Rows.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"

using cheats_tools::navigation::Bookmark;
using cheats_tools::navigation::BookmarkPlace;

namespace
{
    namespace controls = f4cf::imgui::controls;

    // the key of Bookmark here's row: its text, and its targets
    constexpr auto HERE_KEY = "bookmarks.here";

    /**
     * A bookmark's row key: its name, as Go and Remove take it.
     */
    std::string bookmarkKey(const Bookmark& bookmark)
    {
        return "bookmark:" + bookmark.name;
    }

    /**
     * The computer's year now, which a date of this year is told without.
     */
    int currentYear()
    {
        const auto now = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &now);
        return local.tm_year + 1900;
    }
}

namespace cheats_tools::areas::navigation
{
    BookmarksView::BookmarksView(BookmarksHost host)
        : _host(std::move(host))
    {}

    /**
     * Bookmark here and Go where I point at the top, then under the Bookmarks heading the list, newest first, each a row. Where the file is
     * not TOML it says what is wrong in place of the list; with no bookmark, that there is none yet or that the search
     * found none; and where the file left some out, how many.
     */
    std::optional<ui::PointedRow> BookmarksView::draw([[maybe_unused]] const float width, [[maybe_unused]] const float height)
    {
        if (_stale) {
            refresh();
        }
        auto pointed = drawHere();
        if (auto go = drawGoPointed()) {
            pointed = std::move(go);
        }
        controls::sectionHeading(common::text("bookmarks.section"), ImGui::GetCursorScreenPos().x + controls::rowWidth());
        if (!_read.error.empty()) {
            ui::drawMutedText(common::formatText("bookmarks.fileError", _read.error), controls::rowWidth());
        } else if (_shown.empty()) {
            ui::drawMutedText(common::text(_query.empty() ? "bookmarks.none" : "bookmarks.nothingMatches"), controls::rowWidth());
        }
        for (const auto place : _shown) {
            if (auto rowPointed = drawBookmark(place)) {
                pointed = std::move(rowPointed);
            }
        }
        if (_read.skipped > 0) {
            ui::drawMutedText(common::pluralText("bookmarks.skipped", _read.skipped, _read.skipped), controls::rowWidth());
        }
        // a run's result can change the file as the rows are drawn
        if (_stale) {
            refresh();
        }
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the bookmarks it finds by name, and answers how many of them match
     * it, which the area list counts. Asking reads the file the first time.
     */
    std::size_t BookmarksView::search(const search::SearchQuery& query)
    {
        _query = query;
        if (_stale) {
            refresh();
        } else {
            _shown = find(_query);
        }
        return query.empty() ? 0 : _shown.size();
    }

    /**
     * The page is shown: the file is read again, as it may have been edited by hand.
     */
    void BookmarksView::shown([[maybe_unused]] const bool searching)
    {
        _stale = true;
    }

    /**
     * Reads the file again and takes the list's bookmarks.
     */
    void BookmarksView::refresh()
    {
        _read = _host.read ? _host.read() : cheats_tools::navigation::BookmarksRead{};
        _shown = find(_query);
        _stale = false;
    }

    /**
     * The places of the bookmarks whose names the query finds, newest first; every one for an empty query.
     */
    std::vector<std::size_t> BookmarksView::find(const search::SearchQuery& query) const
    {
        std::vector<std::size_t> places;
        for (const auto place : cheats_tools::navigation::newestFirst(_read.bookmarks)) {
            if (query.empty() || search::matches(query, search::FoldedName(_read.bookmarks[place].name))) {
                places.push_back(place);
            }
        }
        return places;
    }

    /**
     * Bookmark here at the cursor: the Name field and Save, which saves where the player is with the name typed, or the
     * place, the date and the time with none. A bookmark made clears the field and reads the file again.
     */
    std::optional<ui::PointedRow> BookmarksView::drawHere()
    {
        const auto label = common::text(HERE_KEY);
        const auto placeholder = common::text("bookmarks.here.placeholder");
        const auto button = common::text("bookmarks.here.save");
        const auto drawn = _here.draw(ImGui::GetCursorScreenPos(),
            { .key = HERE_KEY,
                .label = label,
                .placeholder = placeholder,
                .buttonText = button,
                .maxLength = static_cast<int>(cheats_tools::navigation::BOOKMARK_NAME_MAX_LENGTH),
                .mark = _hereResult.mark() });
        if (drawn.given && _host.run) {
            _host.run(BOOKMARK, { { "name", _here.name() } }, [this](const actions::ActionResult& result) {
                _hereResult.set(result);
                if (result.isDone()) {
                    _here.clear();
                    _stale = true;
                }
            });
        }
        _hereResult.follow(drawn.hovered);
        if (!drawn.hovered) {
            return std::nullopt;
        }
        ui::PointedRow pointed{ .text = label, .help = common::text(drawn.onField ? "bookmarks.here.field.help" : std::string("action.") + BOOKMARK + ".help") };
        _hereResult.tell(pointed);
        return pointed;
    }

    /**
     * Go where I point at the cursor, which has the player point once Go is pressed, with the star.
     */
    std::optional<ui::PointedRow> BookmarksView::drawGoPointed()
    {
        const auto action = std::string("action.") + GO_POINTED;
        const auto label = common::text(action);
        const ui::RowFavorite favorite{ .action = GO_POINTED };
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = GO_POINTED,
                .label = label,
                .buttonText =
                    [&action](int) {
                        return common::text(action + ".button");
                    },
                .wholeRow = false,
                .favorite = &favorite },
            stop,
            _results,
            [&action](const ui::ActionRowDrawn&) {
                return common::text(action + ".help");
            });
        if (drawn.pressed && _host.run) {
            _host.run(GO_POINTED, {}, _results.keeper(GO_POINTED));
        }
        return drawn.pointed;
    }

    /**
     * A bookmark's row at the cursor, an action row (ui::drawActionRow): its name, Remove before Go, pressed on its
     * buttons only, as Go goes through a loading screen, and the favorite star in the slot. Disabled where its plugin or
     * its place is missing, its Remove still pressed. The help line says where it is and when it was saved, or why Go
     * cannot run, or what Remove does.
     */
    std::optional<ui::PointedRow> BookmarksView::drawBookmark(const std::size_t place)
    {
        const auto bookmark = _read.bookmarks[place];
        const auto key = bookmarkKey(bookmark);
        const auto found = ui::foundIn(_query, bookmark.name);
        const auto available = _host.place ? _host.place(bookmark) : BookmarkPlace::Available;
        const auto removeText = common::text(std::string("action.") + REMOVE_BOOKMARK);
        const ui::RowFavorite favorite{ .action = GO_BOOKMARK, .params = { { "name", bookmark.name } } };
        std::size_t stop = 0;
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = bookmark.name,
                .buttonText =
                    [](int) {
                        return common::text(std::string("action.") + GO_BOOKMARK);
                    },
                .enabled = available == BookmarkPlace::Available,
                .found = found,
                .secondText = removeText,
                .secondWhileDisabled = true,
                .wholeRow = false,
                .favorite = &favorite },
            stop,
            _results,
            [&](const ui::ActionRowDrawn& row) {
                if (row.onSecond) {
                    return common::text(std::string("action.") + REMOVE_BOOKMARK + ".help");
                }
                auto help = placeHelp(bookmark);
                if (available == BookmarkPlace::PluginMissing) {
                    help = common::formatText("bookmarks.row.pluginMissing", bookmark.plugin) + " " + help;
                } else if (available == BookmarkPlace::PlaceMissing) {
                    help = common::formatText("bookmarks.row.placeMissing", bookmark.plugin) + " " + help;
                } else {
                    help += " " + common::text("bookmarks.row.go");
                }
                return help;
            });
        if (drawn.pressed && _host.run) {
            _host.run(GO_BOOKMARK, { { "name", bookmark.name } }, _results.keeper(key));
        } else if (drawn.second && _host.run) {
            // a bookmark removed changes the file, which is read again
            _host.run(REMOVE_BOOKMARK, { { "name", bookmark.name } }, [this, key](const actions::ActionResult& result) {
                _results.set(key, result);
                if (result.isDone()) {
                    _stale = true;
                }
            });
        }
        return drawn.pointed;
    }

    /**
     * Where a bookmark is and when it was saved: "Nuka-Town USA, facing east; saved 28 November, 09:41.", the year
     * told where it is not this one, and no date where the file has none that reads.
     */
    std::string BookmarksView::placeHelp(const Bookmark& bookmark) const
    {
        const auto placeText = bookmark.place.empty() ? std::format("{} 0x{:X}", bookmark.plugin, bookmark.localId) : bookmark.place;
        const auto facing = common::text(std::format("bookmarks.facing.{}", cheats_tools::navigation::compassPoint(bookmark.heading)));
        const auto saved = cheats_tools::navigation::parseSaved(bookmark.saved);
        if (!saved) {
            return common::formatText("bookmarks.row.helpNoDate", placeText, facing);
        }
        const auto month = common::text(std::format("bookmarks.month.{}", saved->month));
        const auto date =
            saved->year == currentYear() ? common::formatText("bookmarks.date", saved->day, month) : common::formatText("bookmarks.dateYear", saved->day, month, saved->year);
        return common::formatText("bookmarks.row.help", placeText, facing, date, std::format("{:02}:{:02}", saved->hour, saved->minute));
    }
}
