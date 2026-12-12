#include "ToolPanel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui_internal.h>

#include "ActionRows.h"
#include "Drawing.h"
#include "PageView.h"
#include "Rows.h"
#include "Theme.h"
#include "core/common/CommonUtils.h"
#include "core/common/Texts.h"
#include "core/imgui/controls/Dialogs.h"
#include "core/imgui/controls/Footers.h"
#include "core/imgui/controls/Icons.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Panes.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/SearchFields.h"
#include "core/imgui/controls/Targets.h"
#include "core/imgui/controls/Text.h"
#include "core/imgui/controls/TitleBars.h"
#include "core/imgui/controls/Tree.h"

namespace
{
    namespace controls = cheats_tools::controls;

    // the kinds of the area list's targets, for devbench: an area by its id, a page by `<area>.<page>`
    constexpr std::string_view AREA_TARGET = "area";
    constexpr std::string_view PAGE_TARGET = "page";

    // the key of the front page's Reset all row, its target's too
    constexpr auto RESET_ALL_KEY = "frontPage.resetAll";

    // the key of the front page's last action row, its target's too
    constexpr auto LAST_ACTION_KEY = "frontPage.lastAction";

    // the area list's least width, and the page's least room beside it: the page's at the least panel with the design's
    // list, 24 units, for which its rows are laid out
    constexpr float AREA_LIST_MIN_WIDTH = 4.0f * 48.0f;
    constexpr float PAGE_MIN_WIDTH = 18.0f * 48.0f;

    // the search field's text input, by its id in the area list's window
    constexpr auto QUERY_ID = "##searchQuery";

    // on flat, Ctrl+F or the gamepad's Y starts the search as a press does; VR has no physical keyboard
#ifdef ENABLE_FALLOUT_VR
    constexpr bool SEARCH_SHORTCUT = false;
#else
    constexpr bool SEARCH_SHORTCUT = true;
#endif

    // the confirmation's dialog, by its popup's id
    constexpr auto CONFIRMATION_ID = "##confirmation";

    /**
     * The text of a key where the strings have one, and empty where they have none, as an optional help.
     */
    std::string optionalText(const std::string& key)
    {
        return common::Texts::get().has(key) ? common::text(key) : std::string();
    }

    /**
     * A value's text as its row writes it: the spec's own `text`, else the number with its decimals and unit.
     */
    std::string valueText(const cheats_tools::actions::ValueSpec& spec, const float value)
    {
        return spec.text ? spec.text(value) : std::format("{:.{}f}", value, (std::max)(spec.decimals, 0)) + spec.unit;
    }

    /**
     * The place of the stop nearest a value, the first of two as near.
     */
    std::size_t nearestStop(const std::vector<float>& stops, const float value)
    {
        std::size_t nearest = 0;
        for (std::size_t place = 1; place < stops.size(); ++place) {
            if (std::abs(stops[place] - value) < std::abs(stops[nearest] - value)) {
                nearest = place;
            }
        }
        return nearest;
    }

    /**
     * A value row over its spec's choices: a stepper, or a dropdown where the spec asks, each choice worth the spec's
     * `min` and its place. Returns the value picked.
     */
    std::optional<float> drawChoiceRow(const std::string& name, const cheats_tools::actions::ValueSpec& spec, const controls::Labelled& row)
    {
        const std::vector<std::string_view> options(spec.choices.begin(), spec.choices.end());
        const auto place = std::clamp(std::lround(spec.value - spec.min), 0L, static_cast<long>(options.size()) - 1);
        auto chosen = static_cast<std::size_t>(place);
        if (spec.dropdown ? controls::labelledDropdown(name, chosen, options, row) : controls::labelledStepper(name, chosen, options, row)) {
            return spec.min + static_cast<float>(chosen);
        }
        return std::nullopt;
    }

    /**
     * A value row over its spec's stops: a slider over their places, its box the stop's value. A value off the stops sits
     * at the nearest one, and the box shows the value itself there until the slider is moved off it. Returns the stop
     * picked.
     */
    std::optional<float> drawStopsRow(const std::string& name, const cheats_tools::actions::ValueSpec& spec, const controls::Labelled& row)
    {
        const auto nearest = nearestStop(spec.stops, spec.value);
        const bool offStops = !common::fEqual(spec.stops[nearest], spec.value);
        const auto last = static_cast<long>(spec.stops.size()) - 1;
        const auto stopAt = [&](const float place) {
            return static_cast<std::size_t>(std::clamp(std::lround(place), 0L, last));
        };
        const auto text = [&](const float place) {
            const auto at = stopAt(place);
            return valueText(spec, at == nearest && offStops ? spec.value : spec.stops[at]);
        };
        float place = static_cast<float>(nearest);
        if (controls::labelledSlider(name, place, { .min = 0.0f, .max = static_cast<float>(last), .step = 1.0f }, { .format = text }, row)) {
            return spec.stops[stopAt(place)];
        }
        return std::nullopt;
    }
}

namespace cheats_tools::ui
{
    /**
     * Sets the areas of the area list, as the shipped milestones have them. A selection whose page is gone shows the
     * front page.
     */
    void ToolPanel::setAreas(std::vector<Area> areas)
    {
        _areas = std::move(areas);
        _searchStale = true;
        const auto before = _navigation.selection();
        _navigation.fit(_areas);
        if (_navigation.selection() != before) {
            pageShown();
        }
    }

    /**
     * Draws one frame of the panel: the title bar, the area list and the content pane side by side, and the help line.
     * Settings, Minimize and Close are done after the frame is drawn, as they may take the panel away.
     */
    void ToolPanel::draw()
    {
        _pressActed = false;
        followTextsLanguage();
        _on.clear();
        for (const auto action : _tracker.onActions()) {
            _on.push_back({ .id = action->id, .name = action->onName ? action->onName() : actionName(action->id), .isOverride = action->isOverride });
        }
        updateSearch();

        auto title = drawTitleBar();
        // the body stands a little further from the title bar than a row from a row
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + look().space3 - ImGui::GetStyle().ItemSpacing.y);
        const auto bodyPos = ImGui::GetCursorScreenPos();
        const float bodyHeight = ImGui::GetContentRegionAvail().y - look().space3 - theme::FOOTER_HEIGHT;

        // the area list as wide as it is kept, or narrower where the page would have less than its least room beside it
        const float listMax = (std::max)(AREA_LIST_MIN_WIDTH, ImGui::GetContentRegionAvail().x - look().space4 - PAGE_MIN_WIDTH);
        const float listWidth = std::clamp(_areaListWidth, AREA_LIST_MIN_WIDTH, listMax);
        auto areaList = drawAreaList(bodyHeight, listWidth);
        // the gap beside it, which a drag moves where the host keeps the width, and a narrower panel shows less of it
        const auto split = controls::paneSplitter("AreaSplit", listWidth, AREA_LIST_MIN_WIDTH, listMax, bodyHeight, static_cast<bool>(_actions.areaListResized));
        if (!common::fEqual(split.width, listWidth)) {
            _areaListWidth = split.width;
        }
        if (split.released) {
            _actions.areaListResized(split.width);
        }
        auto content = drawContent(bodyHeight);
        _pressActed = takeStarPressed() || _pressActed;

        auto pointed = content.pointed ? std::move(content.pointed) : areaList.pointed ? std::move(areaList.pointed) : std::move(title.pointed);
        if (pointed) {
            _helpLine.show(*pointed);
        } else if (!content.onRows && !areaList.onRows) {
            if (_lastResult) {
                _helpLine.show({ .text = _lastResult->name, .help = {}, .result = _lastResult->result.message, .status = _lastResult->result.status });
            } else {
                _helpLine.show({ .text = {}, .help = common::text("panel.idle") });
            }
        }

        const auto footer = controls::footer(ImVec2(bodyPos.x, bodyPos.y + bodyHeight + look().space3), {}, theme::FOOTER_HEIGHT);
        _helpLine.draw(footer.left.Min, footer.left.GetWidth());
        drawConfirmation();

        if (const auto after = std::exchange(_afterFrame, nullptr)) {
            after();
        }
    }

    /**
     * The breadcrumbs, `CHEATS & TOOLS » <area> » <page>`, and a fourth, a page under the page, its name, then Settings
     * (where the host opens them), Minimize and Close. The first crumb opens the front page and is the selected one while
     * it is open; an area's crumb opens its first page, a page's crumb goes back to it from the page under it, and an area
     * of one page (Favorites) has no page crumb. The search's "(filtered)" follows its page's crumb only. A press on a
     * button calls the host's.
     */
    ToolPanel::Drawn ToolPanel::drawTitleBar()
    {
        const auto& selection = _navigation.selection();
        std::vector<std::string> texts{ common::text("panel.title") };
        std::vector<controls::Crumb> crumbs;
        if (selection.isFrontPage()) {
            crumbs.push_back({ .text = texts[0], .look = controls::CrumbLook::Selected });
        } else {
            const auto& area = _areas[*selection.area];
            const bool hasPageCrumb = !area.onePage;
            texts.push_back(common::text(areaKey(area)));
            if (hasPageCrumb) {
                texts.push_back(common::text(pageKey(area, area.pages[selection.page])));
            }
            if (selection.child && _child) {
                texts.push_back(_child->name);
            }
            for (std::size_t place = 0; place < texts.size(); ++place) {
                crumbs.push_back({ .text = texts[place], .look = place + 1 == texts.size() ? controls::CrumbLook::Current : controls::CrumbLook::Link });
            }
        }

        // from the right of the bar; Settings only where the host opens them
        const std::array allButtons{ controls::TitleButton{ .name = "Close", .icon = controls::Icon::Cross },
            controls::TitleButton{ .name = "Minimize", .icon = controls::Icon::Minimize },
            controls::TitleButton{ .name = "Settings", .icon = controls::Icon::Gear } };
        const std::array buttonKeys{ "panel.close", "panel.minimize", "panel.settings" };
        const std::span<const controls::TitleButton> buttons(allButtons.data(), _actions.openSettings ? allButtons.size() : allButtons.size() - 1);
        const auto suffix = shownPageFound() && !selection.child ? common::text("search.filtered") : std::string();
        const auto bar = controls::titleBar({ .crumbs = crumbs, .buttons = buttons, .suffix = suffix, .height = theme::TITLEBAR_HEIGHT });

        // the page's crumb, the last but one under a page under it
        const auto pageCrumb = selection.child && _child ? std::optional(texts.size() - 2) : std::nullopt;
        if (bar.pressedCrumb == 0u) {
            _pressActed = openFrontPage() || _pressActed;
        } else if (bar.pressedCrumb && pageCrumb && *bar.pressedCrumb == *pageCrumb) {
            _pressActed = closeChild() || _pressActed;
        } else if (bar.pressedCrumb == 1u && selection.area) {
            _pressActed = openPage(*selection.area, 0) || _pressActed;
        }
        if (bar.pressedButton) {
            _pressActed = true;
            // after the frame: the host may take the panel away
            const std::array pressed{ _actions.close, _actions.minimize, _actions.openSettings };
            _afterFrame = pressed[*bar.pressedButton];
        }
        Drawn drawn;
        if (bar.pointedButton) {
            const std::string key = buttonKeys[*bar.pointedButton];
            drawn.pointed = PointedRow{ .text = common::text(key), .help = common::text(key + ".help") };
        }
        return drawn;
    }

    /**
     * The area list: the search field as its header, then a row for each area, and under the open one the rows of its
     * pages, as Mods Config's tree. An area of one page (Favorites) has no arrow and is itself the selected row. A row
     * whose page has something on has the amber dot, with no count, as has a closed area for any of its pages. While the
     * search has a query, it has only the areas and pages with a match, each expanded and with how many, the matches
     * underlined. Of a width in the panel's pixels.
     */
    ToolPanel::Drawn ToolPanel::drawAreaList(const float height, const float width)
    {
        Drawn drawn;
        const float rowWidth = controls::navRowWidth(width);
        std::optional<std::pair<std::size_t, std::size_t>> pressed;
        if (controls::beginNavPane("Areas", width, height)) {
            drawn.onRows = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
            drawSearchField(rowWidth, drawn);
            if (controls::beginNavRows("AreaRows", width)) {
                if (!_searchQuery.empty()) {
                    drawFoundAreas(rowWidth, drawn, pressed);
                } else {
                    for (std::size_t areaPlace = 0; areaPlace < _areas.size(); ++areaPlace) {
                        drawAreaRows(areaPlace, nullptr, rowWidth, drawn, pressed);
                    }
                }
            }
            controls::endNavRows();
        }
        controls::endNavPane();
        if (pressed) {
            const auto& selection = _navigation.selection();
            const bool shownPage = selection.area == pressed->first && selection.page == pressed->second;
            _pressActed = (shownPage && closeChild()) || openPage(pressed->first, pressed->second) || showSearchedPageAgain(pressed->first, pressed->second) || _pressActed;
        }
        return drawn;
    }

    /**
     * The search field at the top of the area list: idle "Search", or the query typed live on the framework's keyboard
     * with how many rows match and Clear.
     */
    void ToolPanel::drawSearchField(const float rowWidth, Drawn& drawn)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        _queryId = ImGui::GetID(QUERY_ID);
        const auto placeholder = common::text("search.placeholder");
        const auto field = controls::searchField(QUERY_ID,
            pos,
            rowWidth,
            _query,
            { .placeholder = placeholder, .count = _searchQuery.empty() ? std::nullopt : std::optional(_found.count), .shortcut = SEARCH_SHORTCUT });
        if (field.write) {
            _query = *field.write;
        }
        if (field.cleared) {
            setSearchQuery({});
        }
        _pressActed = _pressActed || field.pulse;
        if (field.clearPointed) {
            drawn.pointed = PointedRow{ .text = common::text("search.clear"), .help = common::text("search.clear.help") };
        } else if (field.pointed) {
            drawn.pointed = PointedRow{ .text = placeholder, .help = common::text("search.help") };
        }
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(rowWidth, controls::SEARCH_FIELD_HEIGHT));
    }

    /**
     * The areas the search found, each with its pages, or what says nothing matches.
     */
    void ToolPanel::drawFoundAreas(const float rowWidth, Drawn& drawn, std::optional<std::pair<std::size_t, std::size_t>>& pressed)
    {
        if (_found.areas.empty()) {
            ui::drawMutedText(common::formatText("search.nothing", _query), rowWidth);
            return;
        }
        for (const auto& area : _found.areas) {
            drawAreaRows(area.place, &area, rowWidth, drawn, pressed);
        }
    }

    /**
     * The row of an area, and the rows of its pages under it while it is open, or while the search found them. With
     * the search, the counts are of the rows that match, and a press on an area opens its first page that matches.
     */
    void ToolPanel::drawAreaRows(const std::size_t areaPlace, const search::AreaFound* found, const float rowWidth, Drawn& drawn,
        std::optional<std::pair<std::size_t, std::size_t>>& pressed)
    {
        const auto& selection = _navigation.selection();
        const auto& area = _areas[areaPlace];
        const bool open = selection.area == areaPlace;
        const bool hasPages = !area.onePage;
        const bool expanded = hasPages && (found || open);
        std::size_t onInArea = 0;
        if (!expanded) {
            for (const auto& page : area.pages) {
                onInArea += onCount(page);
            }
        }
        const auto name = common::text(areaKey(area));
        const auto nameFound = foundIn(_searchQuery, name);
        ImGui::PushID(static_cast<int>(areaPlace));
        const auto row = controls::treeRow({ .name = name,
                                               .level = 0,
                                               .arrow = !hasPages  ? controls::TreeArrow::None
                                                        : expanded ? controls::TreeArrow::Open
                                                                   : controls::TreeArrow::Closed,
                                               .selected = open && !hasPages,
                                               .show = _pageChanged && open && !hasPages,
                                               .dot = onInArea > 0,
                                               .found = nameFound,
                                               .count = found && !hasPages ? found->count : 0 },
            rowWidth);
        controls::targets().add(AREA_TARGET, area.id, ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()));
        if (row.pressed) {
            pressed = { areaPlace, found ? found->pages.front().place : 0 };
        }
        if (row.pointed) {
            drawn.pointed = PointedRow{ .text = name, .help = optionalText(areaKey(area) + ".help") };
        }
        const std::size_t pageCount = found ? found->pages.size() : area.pages.size();
        for (std::size_t place = 0; expanded && place < pageCount; ++place) {
            const auto pagePlace = found ? found->pages[place].place : place;
            const auto& page = area.pages[pagePlace];
            const auto pageOn = onCount(page);
            const auto pageName = common::text(pageKey(area, page));
            const auto pageFound = foundIn(_searchQuery, pageName);
            ImGui::PushID(static_cast<int>(pagePlace));
            const auto pageRow = controls::treeRow({ .name = pageName,
                                                       .level = 1,
                                                       .selected = open && selection.page == pagePlace,
                                                       .show = _pageChanged && open && selection.page == pagePlace,
                                                       .dot = pageOn > 0,
                                                       .found = pageFound,
                                                       .count = found ? found->pages[place].count() : 0 },
                rowWidth);
            controls::targets().add(PAGE_TARGET, area.id + "." + page.id, ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax()));
            if (pageRow.pressed) {
                pressed = { areaPlace, pagePlace };
            }
            if (pageRow.pointed) {
                drawn.pointed = PointedRow{ .text = pageName, .help = optionalText(pageKey(area, page) + ".help") };
            }
            ImGui::PopID();
        }
        ImGui::PopID();
    }

    /**
     * The content pane: the front page, the selected page, or the page under it. A page that was just shown starts at
     * its top.
     */
    ToolPanel::Drawn ToolPanel::drawContent(const float height)
    {
        const auto scrollTo = std::exchange(_pageChanged, false) ? std::optional(0.0f) : std::nullopt;
        Drawn drawn;
        if (controls::beginContentPane("Content", height, scrollTo)) {
            const bool onRows = ImGui::IsWindowHovered();
            const auto& selection = _navigation.selection();
            if (selection.isFrontPage()) {
                drawn = drawFrontPage();
            } else if (selection.child && _child) {
                drawn.pointed = _child->view->draw(controls::rowWidth(), ImGui::GetContentRegionAvail().y);
            } else {
                const auto& area = _areas[*selection.area];
                drawn = drawPage(area, area.pages[selection.page]);
            }
            drawn.onRows = onRows;
        }
        controls::endContentPane();
        return drawn;
    }

    /**
     * The front page: On now, each cheat on with its own Turn off and each override held, named by what it holds, with
     * Release; then the last action (drawLastAction); then what the mod spawned this session (drawSpawned); then the
     * Saves, the view the Developer area gives (setSavesView). A section with nothing in it says so. Reset all is
     * devbench's `reset`, with no row.
     */
    ToolPanel::Drawn ToolPanel::drawFrontPage()
    {
        Drawn drawn;
        if (!_searchQuery.empty()) {
            ui::drawMutedText(_found.count > 0 ? common::pluralText("frontPage.searchFound", _found.count, _found.count, _query) : common::formatText("search.nothing", _query),
                controls::rowWidth());
        }
        controls::sectionHeading(common::text("frontPage.onNow"), ImGui::GetCursorScreenPos().x + controls::rowWidth());
        if (_on.empty()) {
            ui::drawText(common::text("frontPage.nothingOn"), controls::rowWidth());
        }
        const auto turnOffText = common::text("frontPage.turnOff");
        const auto releaseText = common::text("frontPage.release");
        std::size_t noStop = 0;
        for (const auto& on : _on) {
            const auto row = drawActionRow(ImGui::GetCursorScreenPos(),
                { .key = on.id,
                    .label = on.name,
                    .buttonText =
                        [&](int) {
                            return on.isOverride ? releaseText : turnOffText;
                        },
                    .tone = controls::Tone::Warning,
                    .dot = true,
                    .mark = _rowResults[on.id].mark() },
                noStop);
            _rowResults[on.id].follow(row.hovered);
            if (row.pressed) {
                keepResult(on.id, on.name, _tracker.turnOff(on.id));
            }
            if (row.hovered) {
                const auto what = common::text(on.isOverride ? "frontPage.releaseHelp" : "frontPage.turnOffHelp");
                const auto where = pageOf(on.id);
                const auto help =
                    where ? common::formatText("frontPage.onHelp", common::text(areaKey(*where->first)), common::text(pageKey(*where->first, *where->second)), what) : what;
                drawn.pointed = pointedRow(on.name, help, on.id);
            }
        }

        drawLastAction(drawn);
        drawSpawned(drawn);
        if (_savesView) {
            if (auto pointed = _savesView->draw(controls::rowWidth(), ImGui::GetContentRegionAvail().y)) {
                drawn.pointed = std::move(pointed);
            }
        }
        return drawn;
    }

    /**
     * The front page's Last action, the session tracker's: one row, named by what its parameters pick (its describe,
     * else the action's name), with Rerun, pressed on its button only as a Go goes through a loading screen, and the
     * star, which keeps it in Favorites. Its result has the info mark until it is read, whatever ran it. One that cannot
     * run now is disabled and says why.
     */
    void ToolPanel::drawLastAction(Drawn& drawn)
    {
        controls::sectionHeading(common::text("frontPage.lastAction"), ImGui::GetCursorScreenPos().x + controls::rowWidth());
        const auto& last = _tracker.lastAction();
        if (!last) {
            ui::drawText(common::text("frontPage.nothingDone"), controls::rowWidth());
            return;
        }
        if (last->serial != _lastActionSerial) {
            _lastActionSerial = last->serial;
            _lastActionResult.set(last->result);
            _lastActionStale = true;
        }
        if (std::exchange(_lastActionStale, false)) {
            _lastActionWhyNot = _registry.whyNot(last->action, last->params);
        }
        const auto name = last->name.empty() ? actionName(last->action) : last->name;
        const RowFavorite favorite{ .action = last->action, .params = last->params, .name = last->name };
        const auto rerunText = common::text("frontPage.rerun");
        std::size_t noStop = 0;
        const auto row = drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = LAST_ACTION_KEY,
                .label = name,
                .buttonText =
                    [&rerunText](int) {
                        return rerunText;
                    },
                .enabled = _lastActionWhyNot.empty(),
                .mark = _lastActionResult.mark(),
                .wholeRow = false,
                .favorite = starOf(favorite) },
            noStop);
        _lastActionResult.follow(row.hovered);
        if (row.pressed) {
            runRow(actions::RERUN_ACTION, {});
        }
        if (row.onStar) {
            drawn.pointed = favoritePointed();
        } else if (row.hovered) {
            PointedRow pointed{ .text = name,
                .help = _lastActionWhyNot.empty() ? common::text("frontPage.lastActionHelp") : common::formatText("favorites.row.cannotRun", _lastActionWhyNot) };
            _lastActionResult.tell(pointed);
            drawn.pointed = std::move(pointed);
        }
    }

    /**
     * The front page's Spawned this session, the session tracker's spawn registry: a row per spawn, its name, how many
     * are left of how many and as what ("Raider · 3 of 5 · as foes"), a power armor frame its set's name alone, with
     * Remove. A press removes from the list being drawn, so it runs after the rows.
     */
    void ToolPanel::drawSpawned(Drawn& drawn)
    {
        controls::sectionHeading(common::text("frontPage.spawned"), ImGui::GetCursorScreenPos().x + controls::rowWidth());
        const auto& spawns = _tracker.spawns().spawns();
        if (spawns.empty()) {
            ui::drawText(common::text("frontPage.nothingSpawned"), controls::rowWidth());
        }
        const auto removeText = common::text("frontPage.remove");
        std::size_t noStop = 0;
        std::optional<int> removeSpawn;
        for (const auto& spawn : spawns) {
            const auto key = std::format("frontPage.spawn.{}", spawn.number);
            const auto left = static_cast<int>(spawn.references.size());
            const auto counted = left == spawn.count ? std::to_string(left) : common::formatText("frontPage.spawnLeft", left, spawn.count);
            const auto label = spawn.kind == actors::SpawnKind::PowerArmor || spawn.kind == actors::SpawnKind::Workbench ? spawn.name
                               : spawn.kind == actors::SpawnKind::Settler
                                   ? common::formatText("frontPage.settlerRow", spawn.name, counted)
                                   : common::formatText("frontPage.spawnRow",
                                         spawn.name,
                                         left == spawn.count ? std::to_string(left) : common::formatText("frontPage.spawnLeft", left, spawn.count),
                                         common::pluralText(std::format("frontPage.spawnAs.{}", actors::dispositionId(spawn.disposition)), spawn.references.size()));
            const auto row = drawActionRow(ImGui::GetCursorScreenPos(),
                { .key = key,
                    .label = label,
                    .buttonText =
                        [&removeText](int) {
                            return removeText;
                        },
                    .mark = _rowResults[key].mark() },
                noStop);
            _rowResults[key].follow(row.hovered);
            if (row.pressed) {
                removeSpawn = spawn.number;
            }
            if (row.hovered) {
                drawn.pointed = pointedRow(label, spawnHelp(spawn), key);
            }
        }

        if (removeSpawn) {
            runRow(actors::REMOVE_SPAWN_ACTION, { { "spawn", *removeSpawn } });
        }
    }

    /**
     * A spawn's help line: when and where it was spawned, how many of its actors are dead and in combat and how far the
     * nearest is (the host's, as the game has them now), and what Remove does. A power armor frame's: when and where it
     * was placed, that the player is in it or how far it is, and what Remove does.
     */
    std::string ToolPanel::spawnHelp(const actors::Spawn& spawn) const
    {
        if (spawn.kind == actors::SpawnKind::PowerArmor || spawn.kind == actors::SpawnKind::Workbench) {
            auto help = spawn.where.empty() ? common::formatText("frontPage.placedWhen", spawn.when) : common::formatText("frontPage.placedWhenWhere", spawn.when, spawn.where);
            if (_actions.spawnStates) {
                const auto states = _actions.spawnStates(spawn);
                if (states.worn) {
                    help += " " + common::text("frontPage.spawnWorn");
                } else if (states.nearestMeters) {
                    help += " " + common::formatText("frontPage.spawnDistance", static_cast<int>(*states.nearestMeters + 0.5f));
                }
            }
            return help + " " + common::text(spawn.kind == actors::SpawnKind::Workbench ? "frontPage.benchRemoveHelp" : "frontPage.frameRemoveHelp");
        }
        auto help = spawn.where.empty() ? common::formatText("frontPage.spawnWhen", spawn.when) : common::formatText("frontPage.spawnWhenWhere", spawn.when, spawn.where);
        if (_actions.spawnStates) {
            const auto states = _actions.spawnStates(spawn);
            std::vector<std::string> parts;
            if (states.dead > 0) {
                parts.push_back(common::formatText("frontPage.spawnDead", states.dead));
            }
            if (states.inCombat > 0) {
                parts.push_back(common::formatText("frontPage.spawnInCombat", states.inCombat));
            }
            if (!parts.empty()) {
                help += " " + common::formatText("frontPage.spawnStates", parts.size() == 1 ? parts[0] : parts[0] + ", " + parts[1]);
            }
            if (states.nearestMeters) {
                help += " " + common::formatText("frontPage.spawnNearest", static_cast<int>(*states.nearestMeters + 0.5f));
            }
        }
        return help + " " + common::text(spawn.kind == actors::SpawnKind::Settler ? "frontPage.settlerRemoveHelp" : "frontPage.spawnRemoveHelp");
    }

    /**
     * A page of an area: a row for each of its actions that is registered; its help is in the help line as the ray is on
     * its name in the area list, not above its rows. A switch shows whether its
     * action is on, in amber with the dot while it is, and a press flips it; an action row runs its action with the
     * defaults of its parameters, or the amount picked where it has stops, a destructive one in red after the
     * confirmation, and each has the favorite star in its slot. A value row is a slider over the game's value, its slot
     * empty (`drawValueRow`), in amber while the switch it is `under` is on. A switch whose action's `check` says why it
     * cannot run is disabled, the help line saying why. Each run's result stays with its row until the row runs again
     * or the page is left. While the search found the page, it has only the rows it found, the matches underlined. A
     * section's heading comes before the first of its rows that is shown, and a row's note, muted, after it; on a page
     * of folding sections, a folding heading with its count (`drawFoldingSection`), its rows left out while it is
     * folded. A page's view comes before its rows, in the height they leave.
     */
    ToolPanel::Drawn ToolPanel::drawPage(const Area& area, const Page& page)
    {
        Drawn drawn;
        if (page.view) {
            const float rowsHeight = static_cast<float>(page.rows.size()) * (look().controlHeight + look().space1);
            const float height = ImGui::GetContentRegionAvail().y - rowsHeight;
            if (auto pointed = page.view->draw(controls::rowWidth(), height)) {
                drawn.pointed = std::move(pointed);
            }
        }
        const auto runText = common::text("row.run");
        const auto found = shownPageFound();
        const std::string* section = nullptr;
        bool sectionFolded = false;
        for (std::size_t place = 0; place < page.rows.size(); ++place) {
            const auto& pageRow = page.rows[place];
            const auto action = _registry.find(pageRow.actionId);
            if (!action || (found && std::ranges::find(found->rows, place) == found->rows.end())) {
                continue;
            }
            if (!pageRow.section.empty() && (!section || *section != pageRow.section)) {
                if (page.foldingSections) {
                    sectionFolded = drawFoldingSection(area, page, pageRow.section, found != nullptr, drawn);
                } else {
                    controls::sectionHeading(common::text(sectionKey(area, page, pageRow.section)), ImGui::GetCursorScreenPos().x + controls::rowWidth());
                }
            }
            section = &pageRow.section;
            if (sectionFolded) {
                continue;
            }
            const auto key = actionKey(action->id);
            const auto name = common::text(key);
            const auto nameFound = foundIn(_searchQuery, name);
            const auto kind = rowKindOf(*action);
            if (kind == RowKind::Switch) {
                const bool on = action->isOn && action->isOn();
                const auto whyNot = action->check ? action->check(actions::Params{}) : std::string();
                const RowFavorite favorite{ .action = action->id };
                const auto row = drawSwitchRow(
                    { .name = name, .on = on, .mark = _rowResults[action->id].mark(), .disabled = !whyNot.empty(), .found = nameFound, .key = action->id, .favorite = &favorite });
                _rowResults[action->id].follow(row.hovered);
                if (row.pressed && whyNot.empty()) {
                    runRow(action->id, { { "on", !on } });
                }
                if (row.onStar) {
                    drawn.pointed = favoritePointed();
                } else if (row.hovered) {
                    drawn.pointed = pointedRow(name, whyNot.empty() ? optionalText(key + ".help") : whyNot, action->id);
                }
            } else if (kind == RowKind::Value) {
                const auto under = pageRow.under.empty() ? nullptr : _registry.find(pageRow.under);
                const bool underOn = under && under->isOn && under->isOn();
                const auto detail = drawValueRow(*action, name, nameFound, underOn);
                if (ImGui::IsItemHovered()) {
                    auto help = optionalText(key + ".help");
                    if (!detail.empty()) {
                        help += help.empty() ? detail : " " + detail;
                    }
                    drawn.pointed = pointedRow(name, help, action->id);
                }
            } else {
                const auto buttonKey = key + ".button";
                const auto buttonText = common::Texts::get().has(buttonKey) ? common::text(buttonKey) : runText;
                const bool hasAmount = !pageRow.stops.empty();
                // an action of no parameters but an amount (and a destructive one's confirm) says why it cannot run now, as a switch does: the row is disabled with it
                const bool noParams = std::ranges::all_of(action->params, [](const actions::ParamDef& param) {
                    return param.name == "confirm" || param.name == "count";
                });
                const auto whyNot = action->check && noParams ? action->check(actions::Params{}) : std::string();
                auto& stop = _rowStops[action->id];
                const RowFavorite favorite{ .action = action->id,
                    .params = hasAmount ? actions::ParamValues{ { "count", pageRow.stops[(std::min)(stop, pageRow.stops.size() - 1)] } } : actions::ParamValues{} };
                const auto row = drawActionRow(ImGui::GetCursorScreenPos(),
                    { .key = action->id,
                        .label = name,
                        .stops = pageRow.stops,
                        .buttonText =
                            [&](const int amount) {
                                return hasAmount && common::Texts::get().has(buttonKey) ? common::formatText(buttonKey, amount) : buttonText;
                            },
                        .tone = action->actionClass == actions::ActionClass::Destructive ? controls::Tone::Error : controls::Tone::Normal,
                        .enabled = whyNot.empty(),
                        .exactAmount = hasAmount,
                        .mark = _rowResults[action->id].mark(),
                        .found = nameFound,
                        .favorite = actions::canFavorite(*action) ? &favorite : nullptr },
                    stop);
                _rowResults[action->id].follow(row.hovered);
                if (row.pressed && whyNot.empty()) {
                    runRow(action->id, hasAmount ? actions::ParamValues{ { "count", *row.pressed } } : actions::ParamValues{});
                }
                if (row.onStar) {
                    drawn.pointed = favoritePointed();
                } else if (ImGui::IsItemHovered()) {
                    drawn.pointed = pointedRow(name, whyNot.empty() ? optionalText(key + ".help") : whyNot, action->id);
                }
            }
            if (pageRow.note) {
                if (const auto note = pageRow.note(); !note.empty()) {
                    ui::drawMutedText(note, controls::rowWidth());
                }
            }
            if (pageRow.below) {
                pageRow.below(controls::rowWidth());
            }
        }
        return drawn;
    }

    /**
     * A value row over the value the game has now, in amber where asked, disabled while it has none or its spec is not
     * enabled, its slot left empty as a value has no
     * Reset: a switch for a setting on or off (`toggle`), a stepper or a dropdown over the spec's choices, a slider over its stops, else a slider over its range, each value's text
     * the spec's own where it has one. A change runs the action with `value`, rounded where the action takes a whole
     * number. A done change tells nothing, as the row shows it; a refused or failed one stays with the row for the help
     * line. Returns the detail the help line tells after the row's help.
     */
    std::string ToolPanel::drawValueRow(const actions::Action& action, const std::string& name, const std::vector<controls::TextRange>& found, const bool amber)
    {
        const auto spec = action.readValue ? action.readValue() : std::nullopt;
        const controls::Labelled row{ .mark = _rowResults[action.id].mark(),
            .tone = amber ? controls::Tone::Warning : controls::Tone::Normal,
            .disabled = !spec || !spec->enabled,
            .found = found,
            .slot = slotWidth(),
            .key = action.id };
        std::optional<float> picked;
        if (spec && spec->toggle) {
            bool on = spec->value > 0.5f;
            const auto offText = common::text("row.off");
            const auto onText = common::text("row.on");
            if (controls::labelledSwitcher(name, on, row, offText.c_str(), onText.c_str())) {
                picked = on ? 1.0f : 0.0f;
            }
        } else if (spec && !spec->choices.empty()) {
            picked = drawChoiceRow(name, *spec, row);
        } else if (spec && !spec->stops.empty()) {
            picked = drawStopsRow(name, *spec, row);
        } else {
            float value = spec ? spec->value : 0.0f;
            const controls::SliderRange range = spec ? controls::SliderRange{ .min = spec->min, .max = spec->max, .step = spec->step } : controls::SliderRange{};
            controls::SliderText text;
            if (spec) {
                text = { .decimals = spec->decimals, .unit = spec->unit, .format = spec->text };
            }
            if (controls::labelledSlider(name, value, range, text, row)) {
                picked = value;
            }
        }
        _rowResults[action.id].follow(ImGui::IsItemHovered());
        if (picked && spec) {
            const float value = *picked;
            const auto param = std::ranges::find(action.params, std::string("value"), &actions::ParamDef::name);
            const bool whole = param != action.params.end() && param->type == actions::ParamType::Int;
            runValue(action.id, { { "value", whole ? actions::Value(static_cast<int>(std::lround(value))) : actions::Value(value) } });
        }
        return spec ? spec->detail : std::string();
    }

    /**
     * The folding heading of a section of a page at the cursor: its name, and its count, the rows of the section that are
     * not a value `under` another, with the amber dot before it while the section is folded and one of its switches is
     * on. A press folds or opens it, kept until the game quits; the sections `openAtFirst` names are open at first, the
     * others folded. While the search found the page, it stays open and a press does nothing, as the search shows its
     * found rows. Its target is the row `section:<section>`. Returns whether its rows are left out.
     */
    bool ToolPanel::drawFoldingSection(const Area& area, const Page& page, const std::string& section, const bool searching, Drawn& drawn)
    {
        const auto key = sectionKey(area, page, section);
        auto folded = _foldedSections.find(key);
        if (folded == _foldedSections.end()) {
            folded = _foldedSections.emplace(key, std::ranges::find(page.openAtFirst, section) == page.openAtFirst.end()).first;
        }
        std::size_t count = 0;
        bool anyOn = false;
        for (const auto& pageRow : page.rows) {
            const auto action = pageRow.section == section ? _registry.find(pageRow.actionId) : nullptr;
            if (!action || !pageRow.under.empty()) {
                continue;
            }
            ++count;
            anyOn = anyOn || (rowKindOf(*action) == RowKind::Switch && action->isOn());
        }
        bool shownFolded = folded->second && !searching;
        const auto pos = ImGui::GetCursorScreenPos();
        ImGui::PushID(key.c_str());
        const auto row = controls::addFoldingRow("##section", shownFolded);
        ImGui::PopID();
        if (row.pressed && !searching) {
            controls::get().pulse();
            folded->second = shownFolded;
        }
        const auto name = common::text(key);
        if (row.shown) {
            const std::array counts{ controls::MarkedCount{ .mark = folded->second && anyOn && !searching ? controls::CountMark::Dot : controls::CountMark::None,
                .text = std::to_string(count),
                .color = colors().muted } };
            controls::drawFoldingHeading(name, pos, controls::rowWidth(), folded->second && !searching, counts);
            controls::targets().add(controls::target::ROW, "section:" + section, ImRect(pos, ImVec2(pos.x + controls::rowWidth(), pos.y + look().controlHeight)));
        }
        if (row.pointed) {
            const auto help = pageKey(area, page) + ".section" + (folded->second ? ".helpFolded" : ".help");
            drawn.pointed = PointedRow{ .text = name, .help = common::Texts::get().has(help + ".other") ? common::pluralText(help, count, count) : std::string() };
        }
        return folded->second && !searching;
    }

    /**
     * What the help line tells of a row the ray is on: its name, the result its row keeps, and its help.
     */
    PointedRow ToolPanel::pointedRow(const std::string& name, const std::string& help, const std::string& resultKey) const
    {
        PointedRow row{ .text = name, .help = help };
        if (const auto found = _rowResults.find(resultKey); found != _rowResults.end()) {
            found->second.tell(row);
        }
        return row;
    }

    /**
     * Keeps the result of a press's run with its row, and as the session's last result.
     */
    void ToolPanel::keepResult(const std::string& key, const std::string& name, actions::ActionResult result)
    {
        _pressActed = true;
        rememberResult(key, name, std::move(result));
    }

    /**
     * Keeps a result with the row of the key, and as the session's last result, which the help line tells.
     */
    void ToolPanel::rememberResult(const std::string& key, const std::string& name, actions::ActionResult result)
    {
        _lastResult = ShownResult{ .name = name, .result = result };
        _rowResults[key].set(std::move(result));
    }

    /**
     * Reset all, devbench's `reset`: turns off what the tracker has on, and keeps what it did as the session's last
     * result. Its data have each action's id, and whether it was turned off.
     */
    actions::ActionResult ToolPanel::resetAll()
    {
        const auto entries = _tracker.resetAll();
        std::size_t turnedOff = 0;
        const actions::ActionResult* notDone = nullptr;
        for (const auto& entry : entries) {
            if (entry.result.isDone()) {
                ++turnedOff;
            } else if (!notDone) {
                notDone = &entry.result;
            }
        }
        auto result = notDone ? actions::ActionResult::failed(common::formatText("frontPage.resetFailed", entries.size() - turnedOff, notDone->message))
                              : actions::ActionResult::done(common::formatText("frontPage.resetDone", turnedOff));
        for (const auto& entry : entries) {
            result.data.emplace_back(entry.id, entry.result.isDone());
        }
        rememberResult(RESET_ALL_KEY, common::text(RESET_ALL_KEY), result);
        return result;
    }

    /**
     * Shows the result of a run that was not a press, as devbench's: kept with the action's row, and as the session's
     * last result, so the help line tells it as a press's.
     */
    void ToolPanel::showResult(const std::string& actionId, actions::ActionResult result)
    {
        if (result.status != actions::ResultStatus::Pending) {
            if (const auto found = _awaiting.find(actionId); found != _awaiting.end()) {
                const auto onResult = std::move(found->second);
                _awaiting.erase(found);
                onResult(result);
            }
        }
        rememberResult(actionId, actionName(actionId), std::move(result));
    }

    /**
     * Runs a value's change, as a value row's slider or stepper let go: at once, as a value is never destructive. A done
     * change tells nothing, as the row shows the value; a refused or failed one stays with the row and is the session's
     * last result, as a press's. The handler gets the result either way.
     */
    void ToolPanel::runValue(const std::string& actionId, const actions::ParamValues& params, RowResultHandler onResult)
    {
        _pressActed = true;
        auto result = _registry.run(actionId, params);
        if (onResult) {
            onResult(result);
        }
        if (result.isDone()) {
            _rowResults.erase(actionId);
        } else {
            rememberResult(actionId, actionName(actionId), std::move(result));
        }
    }

    /**
     * Runs an action as a press on its row asks: a destructive one opens the confirmation first, or runs at once with
     * `confirm` where it does not `ask`; any other runs at once. The row gets each result through `onResult`, and a run
     * that waits for a save its last one as well.
     */
    void ToolPanel::runRow(const std::string& actionId, const actions::ParamValues& params, RowResultHandler onResult)
    {
        _pressActed = true;
        if (const auto action = _registry.find(actionId); action && action->actionClass == actions::ActionClass::Destructive) {
            if (action->ask) {
                ask(actionId, params, std::move(onResult));
                return;
            }
            auto confirmed = params;
            confirmed[std::string(actions::CONFIRM_PARAM)] = true;
            runNow(actionId, confirmed, onResult);
            return;
        }
        runNow(actionId, params, onResult);
    }

    /**
     * Opens the confirmation of an action, which runs it with the params as its verb or Save first is pressed. One is
     * open at a time: another replaces it. Its texts are taken as it opens: the action's own from the params where it
     * makes them, else its strings'.
     */
    void ToolPanel::ask(const std::string& actionId, const actions::ParamValues& params, RowResultHandler onResult)
    {
        const auto prefix = actionKey(actionId) + ".confirm";
        Confirmation confirmation{ .actionId = actionId,
            .params = params,
            .onResult = std::move(onResult),
            .title = common::text(prefix + ".title"),
            .text = common::text(prefix + ".text") };
        if (const auto action = _registry.find(actionId); action && action->confirmTexts) {
            if (const auto checked = _registry.paramsFor(actionId, params); std::holds_alternative<actions::Params>(checked)) {
                auto texts = action->confirmTexts(std::get<actions::Params>(checked));
                confirmation.title = std::move(texts.title);
                confirmation.text = std::move(texts.text);
            }
        }
        _confirmation = std::move(confirmation);
    }

    /**
     * Closes the confirmation without running its action, as Cancel, Back, Minimize and a Close do.
     */
    void ToolPanel::dropConfirmation()
    {
        _confirmation.reset();
    }

    /**
     * Runs an action through the registry, keeps its result with its row and as the session's last, and gives it to
     * the row's handler. A pending result keeps the handler for the run's last result, which `showResult` gives it.
     */
    void ToolPanel::runNow(const std::string& actionId, const actions::ParamValues& params, const RowResultHandler& onResult)
    {
        auto result = _registry.run(actionId, params);
        if (onResult) {
            if (result.status == actions::ResultStatus::Pending) {
                _awaiting[actionId] = onResult;
            }
            onResult(result);
        }
        rememberResult(actionId, actionName(actionId), std::move(result));
    }

    /**
     * The confirmed run of the confirmation's action, with `confirm`, which closes it.
     */
    void ToolPanel::runConfirmed()
    {
        auto confirmation = std::move(*_confirmation);
        _confirmation.reset();
        auto params = confirmation.params;
        params[std::string(actions::CONFIRM_PARAM)] = true;
        _pressActed = true;
        runNow(confirmation.actionId, params, confirmation.onResult);
    }

    /**
     * The confirmation, as the design system's ConfirmDialog, while one is open: its title asks the question, its text
     * says what cannot be put back, and its buttons from the right are the verb and Cancel. It makes no save: the way
     * back is a checkpoint made beforehand.
     */
    void ToolPanel::drawConfirmation()
    {
        if (!controls::beginDialog(CONFIRMATION_ID, _confirmation.has_value(), controls::Tone::Error)) {
            return;
        }
        const auto prefix = actionKey(_confirmation->actionId) + ".confirm";
        const float width = ImGui::GetContentRegionAvail().x;
        const auto drawLine = [width](const std::string& text, const ImU32 color, const float size) {
            ImGui::PushFont(nullptr, size);
            const std::array pieces{ controls::TextPiece{ .text = text, .color = color } };
            const float height = controls::drawWrappedText(pieces, controls::TextAlign::Left, ImGui::GetCursorScreenPos(), width);
            ImGui::PopFont();
            ImGui::Dummy(ImVec2(width, height));
        };
        const auto textColor = ImGui::GetColorU32(ImGuiCol_Text);
        drawLine(_confirmation->title, textColor, look().titleFontSize);
        drawLine(_confirmation->text, textColor, look().bodyFontSize);

        const auto verb = common::text(prefix + ".verb");
        const auto cancel = common::text("confirm.cancel");
        const std::array buttons{ controls::DialogButton{ .label = verb, .look = controls::ButtonLook::Danger },
            controls::DialogButton{ .label = cancel, .look = controls::ButtonLook::Quiet } };
        const int pressed = controls::dialogButtons(buttons);
        ImGui::EndPopup();
        if (pressed == 0) {
            runConfirmed();
        } else if (pressed == 1) {
            _pressActed = true;
            dropConfirmation();
        }
    }

    /**
     * How many of a page's rows are on, as the frame began.
     */
    std::size_t ToolPanel::onCount(const Page& page) const
    {
        std::size_t count = 0;
        for (const auto& row : page.rows) {
            count += std::ranges::count(_on, row.actionId, &OnRow::id);
        }
        return count;
    }

    /**
     * The first page with a row of the action, for where the front page says it lives.
     */
    std::optional<std::pair<const Area*, const Page*>> ToolPanel::pageOf(const std::string& actionId) const
    {
        for (const auto& area : _areas) {
            for (const auto& page : area.pages) {
                if (std::ranges::any_of(page.rows, [&](const PageRow& row) {
                        return row.actionId == actionId;
                    })) {
                    return std::pair{ &area, &page };
                }
            }
        }
        return std::nullopt;
    }

    /**
     * One step back, as a tap of the grip asks: the confirmation first, which it cancels, then an open list, a drag or
     * the search field's edit, then a page under a page to its page, the search's query kept, so a quest opened from a
     * search goes back to the list still filtered, then the search's query, which gives the whole area list and page
     * back, then a page to its area's first page and that to the front page. Returns false on the front page, where Back closes the panel, which
     * is the host's to do.
     */
    bool ToolPanel::back()
    {
        if (_confirmation) {
            dropConfirmation();
            return true;
        }
        if (controls::get().back()) {
            return true;
        }
        if (closeChild()) {
            return true;
        }
        if (!_query.empty()) {
            setSearchQuery({});
            return true;
        }
        if (_navigation.back()) {
            pageShown();
            return true;
        }
        return false;
    }

    /**
     * Shows the front page with nothing kept of the pages, the search or the confirmation before, as the panel opens after
     * a Close.
     */
    void ToolPanel::reset()
    {
        dropConfirmation();
        setSearchQuery({});
        _navigation.openFrontPage();
        pageShown();
    }

    bool ToolPanel::openFrontPage()
    {
        if (!_navigation.openFrontPage()) {
            return false;
        }
        pageShown();
        return true;
    }

    /**
     * Opens a page of an area by their places. One out of the list, or the page that is shown, changes nothing.
     */
    bool ToolPanel::openPage(const std::size_t area, const std::size_t page)
    {
        if (!_navigation.openPage(_areas, area, page)) {
            return false;
        }
        pageShown();
        return true;
    }

    /**
     * Opens a page by its area's id and its own, as a press on a row that leads to another page does (the front page's
     * Every checkpoint), so the press counts as acted. One the panel does not have changes nothing. Returns whether
     * another page is shown.
     */
    bool ToolPanel::openPageById(const std::string_view areaId, const std::string_view pageId)
    {
        for (std::size_t area = 0; area < _areas.size(); ++area) {
            for (std::size_t page = 0; page < _areas[area].pages.size(); ++page) {
                if (_areas[area].id == areaId && _areas[area].pages[page].id == pageId && openPage(area, page)) {
                    _pressActed = true;
                    return true;
                }
            }
        }
        return false;
    }

    /**
     * Opens a page under the page shown, its view and its crumb's name, as a quest's Open does from World » Quests; one
     * open already is replaced. None on the front page. The page under it starts at its top, and its view is told it is
     * shown, while the search has a query or not. A press that opens it counts as acted.
     */
    bool ToolPanel::openChild(std::shared_ptr<PageView> view, std::string name)
    {
        if (!view || _navigation.selection().isFrontPage()) {
            return false;
        }
        _navigation.openChild();
        _child = ChildPage{ .view = std::move(view), .name = std::move(name) };
        _rowResults.clear();
        _pageChanged = true;
        _pressActed = true;
        _child->view->shown(!search::SearchQuery(_query).empty());
        return true;
    }

    /**
     * Goes back from the page under the page shown to the page, which is as it was left: its view is not shown again,
     * so its list keeps its place and its filters. Returns false while there is none.
     */
    bool ToolPanel::closeChild()
    {
        if (!_navigation.selection().child) {
            return false;
        }
        _navigation.back();
        _child.reset();
        _rowResults.clear();
        return true;
    }

    /**
     * A press on the page already shown, in the search's results: the page is shown again, as if just opened, so a view
     * takes the search as one opening it does (Items » Browser sets From and Type to All, as the area list counted).
     * Nothing outside a search, where the press is on the page the panel shows. Returns whether it was shown again.
     */
    bool ToolPanel::showSearchedPageAgain(const std::size_t area, const std::size_t page)
    {
        const auto& selection = _navigation.selection();
        if (_searchQuery.empty() || selection.isFrontPage() || *selection.area != area || selection.page != page) {
            return false;
        }
        pageShown();
        return true;
    }

    /**
     * Another page is shown: the results of the rows before are dropped, it starts at its top, and the stars read the
     * favorites again, so a hand edit of the file shows.
     */
    void ToolPanel::pageShown()
    {
        _rowResults.clear();
        _pageChanged = true;
        _lastActionStale = true;
        if (!_navigation.selection().child) {
            _child.reset();
        }
        if (const auto stars = favoriteStars()) {
            stars->refresh();
        }
        const auto& selection = _navigation.selection();
        if (selection.isFrontPage()) {
            if (_savesView) {
                _savesView->shown(!search::SearchQuery(_query).empty());
            }
        } else if (*selection.area < _areas.size() && selection.page < _areas[*selection.area].pages.size()) {
            if (const auto& view = _areas[*selection.area].pages[selection.page].view) {
                view->shown(!search::SearchQuery(_query).empty());
            }
        }
    }

    /**
     * The texts loaded in another language since the last draw, as Mods Config FO4 VR's menu picks one: every view takes
     * the texts it keeps again, and the search finds its pages and rows by their names in it.
     */
    void ToolPanel::followTextsLanguage()
    {
        const auto& language = common::Texts::get().language();
        if (language == _textsLanguage) {
            return;
        }
        _textsLanguage = language;
        for (const auto& area : _areas) {
            for (const auto& page : area.pages) {
                if (page.view) {
                    page.view->textsChanged();
                }
            }
        }
        if (_savesView) {
            _savesView->textsChanged();
        }
        if (_child) {
            _child->view->textsChanged();
        }
        _searchStale = true;
        _lastActionStale = true;
    }

    /**
     * Gives the search field a query, and ends its edit: as Clear does with none, and for devbench, which types no keys.
     */
    void ToolPanel::setSearchQuery(std::string query)
    {
        _query = std::move(query);
        if (controls::get().isTextEdited(_queryId)) {
            controls::get().endTextEdit();
        }
    }

    /**
     * Searches the areas again as the query changed, or the areas did: the names as the panel shows them, of the rows
     * whose action is registered, and the entries of each page's view, which keeps the query to show what matches.
     */
    void ToolPanel::updateSearch()
    {
        if (_query == _searchedText && !_searchStale) {
            return;
        }
        _searchedText = _query;
        _searchStale = false;
        _searchQuery = search::SearchQuery(_query);
        std::vector<search::SearchArea> texts;
        for (const auto& area : _areas) {
            auto& areaText = texts.emplace_back(search::SearchArea{ .name = common::text(areaKey(area)) });
            for (const auto& page : area.pages) {
                auto& pageText = areaText.pages.emplace_back(search::SearchPage{ .name = common::text(pageKey(area, page)) });
                if (page.view) {
                    pageText.viewCount = page.view->search(_searchQuery);
                }
                for (std::size_t place = 0; place < page.rows.size(); ++place) {
                    if (_registry.find(page.rows[place].actionId)) {
                        pageText.rows.push_back({ .place = place, .name = common::text(actionKey(page.rows[place].actionId)) });
                    }
                }
            }
        }
        _found = search::searchAreas(texts, _searchQuery);
    }

    /**
     * What the search found of the page that is shown: null on the front page, with no query, and for a page it did not
     * find, which is shown whole.
     */
    const search::PageFound* ToolPanel::shownPageFound() const
    {
        const auto& selection = _navigation.selection();
        if (_searchQuery.empty() || selection.isFrontPage()) {
            return nullptr;
        }
        return _found.page(*selection.area, selection.page);
    }
}
