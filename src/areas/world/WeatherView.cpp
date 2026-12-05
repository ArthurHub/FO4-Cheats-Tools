#include "WeatherView.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <utility>

#include <imgui_internal.h>

#include "core/common/Texts.h"
#include "core/imgui/controls/Labelled.h"
#include "core/imgui/controls/Rows.h"
#include "core/imgui/controls/Targets.h"
#include "ui/ActionRows.h"
#include "ui/Drawing.h"
#include "ui/Rows.h"
#include "ui/SectionedListPane.h"

using cheats_tools::world::KIND_COUNT;
using cheats_tools::world::KIND_IDS;
using cheats_tools::world::Weather;
using cheats_tools::world::WeatherKind;
using cheats_tools::world::WeatherList;

namespace
{
    namespace controls = f4cf::imgui::controls;
    using cheats_tools::ui::look;

    // the keys of the Weather section's rows that are no action's, their targets' too
    constexpr auto NOW_KEY = "weather.now";
    constexpr auto BLEND_KEY = "weather.blend";
    constexpr auto WEATHER_SECTION_KEY = "section:weather";

    // the Weather section's rows: Now, Hold the weather and Blend in
    constexpr float WEATHER_ROWS = 3.0f;

    std::string kindId(const WeatherKind kind)
    {
        return std::string(KIND_IDS[static_cast<std::size_t>(kind)]);
    }

    /**
     * A kind's name, its section heading's text: "weather.kind.rain".
     */
    std::string kindName(const WeatherKind kind)
    {
        return common::text("weather.kind." + kindId(kind));
    }

    /**
     * The ranges of a weather's name that the query finds, by the words of its editor ID.
     */
    std::vector<controls::TextRange> foundRanges(const cheats_tools::search::SearchQuery& query, const std::string& name)
    {
        std::vector<controls::TextRange> ranges;
        for (const auto& range : cheats_tools::search::matchIdentifierRanges(query, name)) {
            ranges.push_back({ .begin = range.begin, .end = range.end });
        }
        return ranges;
    }
}

namespace cheats_tools::areas::world
{
    /**
     * The whole page in one scrolling pane, as the design's: the Weather section's folding heading and, while it is
     * open, its rows, at the top as the list's lead; then the weathers in sections folding by kind. Before the game's
     * data is loaded it says the weathers are read then; with no weather, that the search found none.
     */
    std::optional<ui::PointedRow> WeatherView::draw(const float width, const float height)
    {
        const auto pos = ImGui::GetCursorScreenPos();
        const auto now = _host.now();
        const auto list = _host.list();
        if (!list) {
            _list.clear();
            _shown.clear();
        } else if (_list.stale() || _shownList != list) {
            refresh(*list);
        }
        const float rowStep = look().controlHeight + look().space2;
        // the pane reaches into the room of the content pane's scroll bar, which does not show, so its own scroll bar is
        // at the pane's edge, as the other pages'
        auto pointed = ui::drawSectionedList(_list,
            { .id = "WeatherRows",
                .size = ImVec2(ImGui::GetContentRegionAvail().x, (std::max)(look().controlHeight, height)),
                .headingHelp = "weather.section",
                .empty = common::text(!list                   ? "weather.notReadYet"
                                      : _list.query().empty() ? "weather.none"
                                                              : "weather.nothingMatches"),
                .leadHeight = look().controlHeight + (_weatherFolded ? 0.0f : rowStep * WEATHER_ROWS),
                .lead =
                    [&](const float left, const float top) {
                        auto leadPointed = drawWeatherHeading(controls::rowWidth());
                        if (!_weatherFolded) {
                            if (auto rows = drawWeatherRows(now, left, top + look().controlHeight)) {
                                leadPointed = std::move(rows);
                            }
                        }
                        return leadPointed;
                    },
                .drawRow =
                    [&](const std::size_t section, const std::size_t row, float) {
                        return drawWeather(*list, _sections[section].weathers[row], now);
                    } });
        ImGui::SetCursorScreenPos(pos);
        ImGui::Dummy(ImVec2(width, height));
        return pointed;
    }

    /**
     * Keeps the panel's query, so the list shows only the weathers it finds, and answers how many weathers match it,
     * which the area list counts. Asking reads the list the first time.
     */
    std::size_t WeatherView::search(const search::SearchQuery& query)
    {
        _list.setQuery(query);
        if (query.empty()) {
            return 0;
        }
        const auto list = _host.list();
        return list ? list->find(std::nullopt, query).size() : 0;
    }

    void WeatherView::shown([[maybe_unused]] const bool searching)
    {
        _list.markStale();
    }

    /**
     * Takes the list's sections again: each kind with the weathers the query finds, a kind with none left out.
     */
    void WeatherView::refresh(const WeatherList& list)
    {
        _sections.clear();
        _shown.clear();
        std::vector<ui::ListSection> sections;
        for (std::size_t kind = 0; kind < KIND_COUNT; ++kind) {
            auto weathers = list.find(static_cast<WeatherKind>(kind), _list.query());
            if (weathers.empty()) {
                continue;
            }
            const auto weatherKind = static_cast<WeatherKind>(kind);
            sections.push_back({ .id = kindId(weatherKind), .name = kindName(weatherKind), .count = weathers.size(), .rows = weathers.size() });
            _shown.insert(_shown.end(), weathers.begin(), weathers.end());
            _sections.push_back({ .kind = weatherKind, .weathers = std::move(weathers) });
        }
        _list.setSections(std::move(sections), ui::Headings::Folding);
        _shownList = &list;
    }

    /**
     * The Weather section's folding heading at the cursor; a press folds or opens it, which is kept for the session.
     */
    std::optional<ui::PointedRow> WeatherView::drawWeatherHeading(const float width)
    {
        std::optional<ui::PointedRow> pointed;
        const auto pos = ImGui::GetCursorScreenPos();
        ImGui::PushID(WEATHER_SECTION_KEY);
        const auto row = controls::addFoldingRow("##section", _weatherFolded);
        ImGui::PopID();
        if (row.pressed) {
            controls::get().pulse();
        }
        const auto name = common::text("weather.section");
        if (row.shown) {
            controls::drawFoldingHeading(name, pos, width, _weatherFolded);
            controls::targets().add(controls::target::ROW, WEATHER_SECTION_KEY, ImRect(pos, ImVec2(pos.x + width, pos.y + look().controlHeight)));
        }
        if (row.pointed) {
            pointed = ui::PointedRow{ .text = name, .help = common::text(_weatherFolded ? "weather.section.weather.helpFolded" : "weather.section.weather.help") };
        }
        return pointed;
    }

    /**
     * The Weather section's rows, a row and a gap apart from `top` in the pane: Now, the weather showing, read-only, its
     * plugin and a blend under way in the help line; Hold the weather, the action's switch, amber while on, with the
     * star; and Blend in, the page's own switch for how Set changes the weather, its slot empty.
     */
    std::optional<ui::PointedRow> WeatherView::drawWeatherRows(const std::optional<WeatherNow>& now, const float left, const float top)
    {
        std::optional<ui::PointedRow> pointed;
        const float rowWidth = controls::rowWidth();
        const float rowStep = look().controlHeight + look().space2;

        ImGui::SetCursorPos(ImVec2(left, top));
        const auto nowName = common::text(NOW_KEY);
        controls::labelledValue(nowName, now ? now->name : common::text("weather.now.none"), { .slot = ui::slotWidth(), .key = NOW_KEY });
        if (ImGui::IsItemHovered()) {
            auto help = common::text("weather.now.help");
            if (now && !now->plugin.empty()) {
                help += " " + common::formatText("weather.from", now->plugin);
            }
            if (now && !now->blendingFrom.empty()) {
                help += " " + common::formatText("weather.now.blending", now->blendingFrom, std::lround(now->blended * 100.0f));
            }
            if (now && !now->next.empty()) {
                help += " " + common::formatText("weather.now.next", now->next);
            }
            pointed = ui::PointedRow{ .text = nowName, .help = help };
        }

        const auto offText = common::text("row.off");
        const auto onText = common::text("row.on");
        const auto holdName = common::text(std::string("action.") + HOLD_WEATHER);
        const bool held = _host.held();
        ImGui::SetCursorPos(ImVec2(left, top + rowStep));
        bool hold = held;
        const auto holdPos = ImGui::GetCursorScreenPos();
        const bool holdPressed = controls::labelledSwitcher(holdName,
            hold,
            { .mark = _resultHold ? _result.mark() : controls::Mark::None,
                .tone = held ? controls::Tone::Warning : controls::Tone::Normal,
                .dot = held,
                .slot = ui::slotWidth(),
                .key = HOLD_WEATHER },
            offText.c_str(),
            onText.c_str());
        const bool holdHovered = ImGui::IsItemHovered();
        const ui::RowFavorite holdFavorite{ .action = HOLD_WEATHER };
        const bool onStar = ui::drawFavoriteStar(ui::slotBox(holdPos.x + rowWidth, holdPos.y), holdHovered, holdFavorite, HOLD_WEATHER);
        if (_resultHold) {
            _result.follow(holdHovered);
        }
        if (holdPressed) {
            _host.run(HOLD_WEATHER, { { "on", !held } }, [this](const actions::ActionResult& result) {
                _result.set(result);
                _resultHold = true;
                _resultWeather.reset();
            });
        }
        if (onStar) {
            pointed = ui::favoritePointed();
        } else if (holdHovered) {
            ui::PointedRow row{ .text = holdName, .help = common::text(std::string("action.") + HOLD_WEATHER + ".help") };
            if (_resultHold) {
                _result.tell(row);
            }
            pointed = std::move(row);
        }

        ImGui::SetCursorPos(ImVec2(left, top + rowStep * 2.0f));
        const auto blendName = common::text(BLEND_KEY);
        controls::labelledSwitcher(blendName, _blend, { .slot = ui::slotWidth(), .key = BLEND_KEY }, offText.c_str(), onText.c_str());
        if (ImGui::IsItemHovered()) {
            pointed = ui::PointedRow{ .text = blendName, .help = common::text("weather.blend.help") };
        }
        return pointed;
    }

    /**
     * A weather's row at the cursor: its name, the Now tag on the weather showing, Set, which a press anywhere on the row
     * runs with Blend in's choice, and the favorite star in the slot. Disabled while no game is loaded. The help line
     * says its plugin and kind, and what Set does.
     */
    std::optional<ui::PointedRow> WeatherView::drawWeather(const WeatherList& list, const std::size_t place, const std::optional<WeatherNow>& now)
    {
        std::optional<ui::PointedRow> pointed;
        const auto& weather = list.weathers()[place];
        const auto key = std::format("{}:0x{:X}", weather.record.plugin, weather.record.localId);
        const auto found = foundRanges(_list.query(), weather.name);
        const auto nowTag = common::text("weather.tag.now");
        const bool showing = now && now->formId == weather.record.formId;
        std::size_t stop = 0;
        const ui::RowFavorite favorite{ .action = SET_WEATHER,
            .params = { { "weather", actions::FormRef{ .plugin = weather.record.plugin, .localId = weather.record.localId } }, { "blend", _blend } } };
        const auto drawn = ui::drawActionRow(ImGui::GetCursorScreenPos(),
            { .key = key,
                .label = weather.name,
                .buttonText =
                    [](int) {
                        return common::text("weather.set");
                    },
                .enabled = now.has_value(),
                .mark = _resultWeather == place ? _result.mark() : controls::Mark::None,
                .found = found,
                .tag = showing ? std::string_view(nowTag) : std::string_view(),
                .favorite = &favorite },
            stop);
        if (drawn.pressed) {
            _host.run(SET_WEATHER, favorite.params, [this, place](const actions::ActionResult& result) {
                _result.set(result);
                _resultWeather = place;
                _resultHold = false;
            });
        }
        if (_resultWeather == place) {
            _result.follow(drawn.hovered);
        }
        if (drawn.onStar) {
            pointed = ui::favoritePointed();
        } else if (drawn.hovered) {
            ui::PointedRow row{ .text = weather.name,
                .help = common::formatText("weather.row.help", weather.record.plugin, common::text("weather.kind." + kindId(weather.kind) + ".a")) };
            if (_resultWeather == place) {
                _result.tell(row);
            }
            pointed = std::move(row);
        }
        return pointed;
    }
}
