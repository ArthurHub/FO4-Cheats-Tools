#include "ValuesView.h"

#include <algorithm>
#include <format>

#include "core/common/Texts.h"
#include "core/perf/Perf.h"

using cheats_tools::records::ListedRecord;
using cheats_tools::records::RecordIndex;
using cheats_tools::settings::sameValue;

namespace cheats_tools::areas
{
    /**
     * A text of the page's own, by its key after the page's prefix.
     */
    std::string ValuesView::textOf(const std::string_view key) const
    {
        return common::text(std::format("{}.{}", _page.texts, key));
    }

    /**
     * The whole page in one scrolling pane (ui::FilteredList): the filters at the top as the list's lead, then the
     * values. The row whose value is typed is drawn wherever it is, as its text input needs.
     */
    std::optional<ui::PointedRow> ValuesView::draw(const float width, const float height)
    {
        const auto index = _host.index();
        return _browser.draw(width,
            height,
            { .id = _page.listId,
                .index = index,
                .refresh =
                    [&] {
                        refresh(*index);
                    },
                .countEverywhere =
                    [&] {
                        return index->find(std::nullopt, _browser.query()).size();
                    },
                .lead =
                    [&] {
                        return lead();
                    },
                .pinned =
                    [&] {
                        return _typed.pinned();
                    },
                .drawRow =
                    [&](std::size_t, const std::size_t row, float) {
                        return drawValue(*index, row);
                    } });
    }

    /**
     * Keeps the panel's query, so the page shows only the values it finds, and answers how many of every plugin and
     * of all that Show has match it, which the area list counts.
     */
    std::size_t ValuesView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("ValuesView::search");
        return _browser.search(query, [&] {
            const auto index = _host.index();
            return index ? index->find(std::nullopt, query).size() : 0;
        });
    }

    /**
     * The page is shown: opened by a search, it shows what the search found in every plugin, as the area list counted
     * it.
     */
    void ValuesView::shown(const bool searching)
    {
        if (searching) {
            _plugin.reset();
            _shown = ValuesShown::All;
        }
        _browser.markStale();
    }

    void ValuesView::setSource(const std::optional<std::size_t> plugin)
    {
        _plugin = plugin;
        _browser.markStale();
    }

    void ValuesView::setShown(const ValuesShown shown)
    {
        _shown = shown;
        _browser.markStale();
    }

    /**
     * Whether a choice of Show has a value, by what it is at now.
     */
    bool ValuesView::isShown(const ListedRecord& listed, const ValuesShown shown) const
    {
        const float value = _host.value(listed);
        const bool zero = sameValue(value, 0.0f);
        switch (shown) {
        case ValuesShown::Switches:
            return zero || sameValue(value, 1.0f);
        case ValuesShown::NotZero:
            return !zero;
        case ValuesShown::Modified:
            return _host.modified(listed);
        case ValuesShown::Changed:
            return _host.start(listed).has_value();
        default:
            return true;
        }
    }

    /**
     * Takes the page's values again, by what they are at now, and the options of From and Show with their counts: each
     * plugin with values Show has, the one chosen always, and every choice of Show. A row stays until the next time,
     * as a value changed under the ray may no longer be one Show has.
     */
    void ValuesView::refresh(const RecordIndex& index)
    {
        const auto& values = index.records();
        std::vector<std::size_t> ofPlugin(index.plugins().size(), 0);
        std::vector<std::size_t> ofShown(_page.shows.size(), 0);
        std::size_t total = 0;
        for (const auto& value : values) {
            if (isShown(value, _shown)) {
                ++ofPlugin[value.plugin];
                ++total;
            }
            if (!_plugin || value.plugin == *_plugin) {
                for (std::size_t shown = 0; shown < ofShown.size(); ++shown) {
                    ofShown[shown] += isShown(value, _page.shows[shown]) ? 1 : 0;
                }
            }
        }
        _sources = ui::pluginOptions(common::text(_page.allPlugins), index, _plugin, [&](const std::optional<std::size_t> plugin) {
            return plugin ? ofPlugin[*plugin] : total;
        });
        _shows.clear();
        for (std::size_t shown = 0; shown < ofShown.size(); ++shown) {
            _shows.add(_page.shows[shown], textOf(std::format("show.{}", VALUES_SHOWN_IDS[static_cast<std::size_t>(_page.shows[shown])])), ofShown[shown]);
            if (shown == 0) {
                _shows.addRule();
            }
        }

        _listed = index.find(_plugin, _browser.query());
        std::erase_if(_listed, [&](const std::size_t place) {
            return !isShown(values[place], _shown);
        });
        std::vector<ui::ListSection> sections;
        if (!_listed.empty()) {
            sections.push_back({ .id = _page.texts, .count = _listed.size(), .rows = _listed.size() });
        }
        _browser.list().setSections(std::move(sections), ui::Headings::None);
    }

    /**
     * What stands above the values: the heading, what the filters choose ("Fallout4.esm · Not zero"), then From and
     * Show, each its options with their counts, a rule after the first.
     */
    ui::FilterLead ValuesView::lead()
    {
        ui::FilterLead lead{ .heading = std::format("{} \xC2\xB7 {}", _sources.nameOf(_plugin), _shown == ValuesShown::All ? common::text(_page.allValues) : _shows.nameOf(_shown)),
            .listed = _listed.size() };
        lead.choices.push_back(_sources.choice(_page.fromKey, _plugin, textOf("from.help"), [this](const auto chosen) {
            setSource(chosen);
        }));
        lead.choices.push_back(_shows.choice(_page.showKey, _shown, textOf("show.help"), [this](const auto chosen) {
            setShown(chosen);
        }));
        return lead;
    }

    /**
     * A value's row: its editor ID, what of it the search found, and what it is at, as Off and On while Show lists the
     * switches, else as a slider in whole steps while it is a whole number; and Reset while it is changed. The help line
     * has the host's text and what the value was before.
     */
    std::optional<ui::PointedRow> ValuesView::drawValue(const RecordIndex& index, const std::size_t row)
    {
        const auto& listed = index.records()[_listed[row]];
        const auto& plugin = index.plugins()[listed.plugin];
        const auto key = std::format("{}:0x{:X}", plugin, listed.localId);
        const actions::FormRef form{ .plugin = plugin, .localId = listed.localId };
        const float value = _host.value(listed);
        const auto start = _host.start(listed);
        const auto found = ui::foundInIdentifier(_browser.query(), listed.editorId);
        const bool isSwitch = sameValue(value, 0.0f) || sameValue(value, 1.0f);
        const auto drawn = _typed.draw({ .key = key,
                                           .name = listed.editorId,
                                           .found = found,
                                           .mark = _results.mark(key),
                                           .value = value,
                                           .start = start ? std::optional<cheats_tools::settings::SettingValue>(*start) : std::nullopt,
                                           .asSwitch = _shown == ValuesShown::Switches && isSwitch,
                                           .wholeSteps = true },
            { 0, row });
        if (drawn.set) {
            _host.run(_page.setAction, { { _page.formParam, form }, { actions::VALUE_PARAM, std::get<float>(*drawn.set) } }, ui::keepRefusal(_results, key));
        } else if (drawn.reset) {
            _host.run(_page.resetAction, { { _page.formParam, form } }, ui::keepRefusal(_results, key));
        }
        _results.follow(key, drawn.hovered);
        if (!drawn.hovered) {
            return std::nullopt;
        }
        const auto startText = start ? cheats_tools::settings::valueText(*start) : std::string();
        if (drawn.onReset) {
            return ui::PointedRow{ .text = common::text("values.reset"), .help = common::formatText("values.reset.help", listed.editorId, startText) };
        }
        auto help = _host.help(listed, plugin);
        if (start) {
            help += " " + common::formatText("values.was", startText);
        }
        ui::PointedRow pointed{ .text = listed.editorId, .help = std::move(help) };
        _results.tell(key, pointed);
        return pointed;
    }
}
