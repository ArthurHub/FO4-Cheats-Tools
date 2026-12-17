#include "FavoritesView.h"

#include <algorithm>
#include <ctime>
#include <format>
#include <utility>
#include <variant>

#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Rows.h"
#include "navigation/Bookmarks.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"
#include "ui/SectionedListPane.h"

using cheats_tools::favorites::Favorite;
using cheats_tools::favorites::FavoriteSection;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::look;

    int currentYear()
    {
        const auto now = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &now);
        return local.tm_year + 1900;
    }

    /**
     * The int `count` of a favorite's parameters, the amount its verb says ("Add 25"), where it has one.
     */
    std::optional<int> countOf(const cheats_tools::actions::ParamValues& params)
    {
        const auto found = params.find(cheats_tools::actions::COUNT_PARAM);
        if (found == params.end()) {
            return std::nullopt;
        }
        const auto count = std::get_if<int>(&found->second);
        return count ? std::optional(*count) : std::nullopt;
    }
}

namespace cheats_tools::areas::favorites
{
    FavoritesView::FavoritesView(actions::ActionRegistry& registry, FavoritesHost host)
        : _registry(registry),
          _host(std::move(host))
    {}

    /**
     * The target key of a favorite's row, by its place in the file from 1, as `favorites.remove` takes it.
     */
    std::string FavoritesView::rowKey(const std::size_t place)
    {
        return std::format("favorite:{}", place + 1);
    }

    /**
     * The favorites in the height given, in a scrolling pane of its own, under a folding heading per area, each a row a
     * gap apart. Until the first read is done it says they are being read; with none it says how to make one, and where
     * the file is not TOML what is wrong, in the list's place.
     */
    std::optional<ui::PointedRow> FavoritesView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        takeRead();
        if (_list.stale()) {
            refresh();
        }
        const auto empty = !_hasRead             ? common::text("favorites.page.notReadYet")
                           : _read.error.empty() ? common::text("favorites.page.none")
                                                 : common::formatText("favorites.page.fileError", _read.error);
        // the list reaches into the room of the content pane's scroll bar, which does not show, so its own scroll bar is
        // at the pane's edge, as the other lists'
        auto pointed = ui::drawSectionedList(_list,
            { .id = "FavoriteRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(look().controlHeight, height)),
                .headingHelp = "favorites.section",
                .empty = empty,
                .drawRow = [&](const std::size_t section, const std::size_t row, float) {
                    return drawFavorite(_sections[section].favorites[row]);
                } });
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * The page is shown: the store reads the file again, on a worker, and the page takes that read once it is done, so a
     * hand edit shows and a favorite whose star was pressed off is gone; the rows' results are dropped.
     */
    void FavoritesView::shown([[maybe_unused]] const bool searching)
    {
        if (const auto store = _host.store ? _host.store() : nullptr) {
            store->reload();
        }
        _awaitingRead = true;
        _results.clear();
    }

    /**
     * Takes the store's favorites once the read asked for as the page was shown is done. Until then the page keeps the
     * list it has, so a star pressed off keeps its row while the page is shown.
     */
    void FavoritesView::takeRead()
    {
        const auto store = _awaitingRead && _host.store ? _host.store() : nullptr;
        if (!store) {
            return;
        }
        const auto read = store->current();
        if (!read || store->reading()) {
            return;
        }
        _read = *read;
        _hasRead = true;
        _awaitingRead = false;
        _list.markStale();
    }

    /**
     * The sections of the favorites taken, and why each cannot run.
     */
    void FavoritesView::refresh()
    {
        _sections = cheats_tools::favorites::favoriteSections(_read.favorites);
        _whyNot.clear();
        for (const auto& favorite : _read.favorites) {
            _whyNot.push_back(_registry.whyNot(favorite.action, favorite.params));
        }
        // a file that is not TOML lists nothing, its error in the list's place
        std::vector<ui::ListSection> sections;
        if (_read.error.empty()) {
            for (const auto& section : _sections) {
                const auto areaKey = "area." + section.area;
                sections.push_back({ .id = section.area,
                    .name = common::Texts::get().has(areaKey) ? common::text(areaKey) : section.area,
                    .count = section.favorites.size(),
                    .rows = section.favorites.size() });
            }
        }
        _list.setSections(std::move(sections), ui::Headings::Folding);
    }

    /**
     * A favorite's row at the cursor, its action's own with the kept parameters, named as it was when kept: a switch
     * showing whether it is on, in amber with the dot while it is, a press flipping it; any other an action row with its
     * verb, pressed on its button only, as a Go goes through a loading screen. One that cannot run is disabled. Its star
     * removes it and puts it back, the row staying while the page is shown.
     */
    std::optional<ui::PointedRow> FavoritesView::drawFavorite(const std::size_t place)
    {
        const auto& favorite = _read.favorites[place];
        const auto action = _registry.find(favorite.action);
        const auto key = rowKey(place);
        const auto name = !favorite.name.empty() ? favorite.name : ui::actionName(favorite.action);
        const bool canRun = _whyNot[place].empty();
        const ui::RowFavorite star{ .action = favorite.action, .params = favorite.params, .name = favorite.name, .kept = favorite.kept };
        const auto help = [&] {
            const auto stars = ui::favoriteStars();
            return rowHelp(place, stars && stars->isKept(star));
        };
        if (action && ui::rowKindOf(*action) == ui::RowKind::Switch) {
            const bool on = action->isOn();
            const auto row = ui::drawSwitchRow({ .name = name, .on = on, .disabled = !canRun, .key = key, .favorite = &star }, _results, help);
            if (row.pressed && canRun) {
                _host.run(favorite.action, { { actions::ON_PARAM, !on } }, _results.keeper(key));
            }
            return row.pointed;
        }
        std::size_t stop = 0;
        const auto verbText = verb(favorite);
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = name,
                .buttonText =
                    [&verbText](int) {
                        return verbText;
                    },
                .enabled = canRun,
                .wholeRow = false,
                .favorite = &star },
            stop,
            _results,
            [&](const ui::ActionRowDrawn&) {
                return help();
            });
        if (drawn.pressed && canRun) {
            _host.run(favorite.action, favorite.params, _results.keeper(key));
        }
        return drawn.pointed;
    }

    /**
     * The verb of a favorite's action row: its action's button text (`action.<id>.button`), with the amount of its
     * `count` where it has one ("Add 25"), else Run.
     */
    std::string FavoritesView::verb(const Favorite& favorite) const
    {
        const auto key = "action." + favorite.action + ".button";
        if (!common::Texts::get().has(key)) {
            return common::text("row.run");
        }
        // the defaults filled in, so a count left out of the file says the one it runs with
        const auto filled = _registry.favoriteParams(favorite.action, favorite.params);
        const auto values = std::get_if<actions::ParamValues>(&filled);
        const auto count = countOf(values ? *values : favorite.params);
        return count ? common::formatText(key, *count) : common::text(key);
    }

    /**
     * What the help line says of a favorite: why it cannot run; that it is no longer a favorite, while its row stays;
     * else when it was kept and that a press runs it, the year told where it is not this one.
     */
    std::string FavoritesView::rowHelp(const std::size_t place, const bool kept) const
    {
        if (!_whyNot[place].empty()) {
            return common::formatText("favorites.row.cannotRun", _whyNot[place]);
        }
        if (!kept) {
            return common::text("favorites.row.removed");
        }
        const auto time = cheats_tools::navigation::parseSaved(_read.favorites[place].kept);
        if (!time) {
            return common::text("favorites.row.helpNoDate");
        }
        const auto month = common::text(std::format("bookmarks.month.{}", time->month));
        const auto date =
            time->year == currentYear() ? common::formatText("bookmarks.date", time->day, month) : common::formatText("bookmarks.dateYear", time->day, month, time->year);
        return common::formatText("favorites.row.help", date, std::format("{:02}:{:02}", time->hour, time->minute));
    }
}
