#include "GlobalsView.h"

#include <algorithm>
#include <format>

#include "GameValues.h"
#include "core/common/Texts.h"
#include "core/perf/Perf.h"

using cheats_tools::settings::Global;
using cheats_tools::settings::GlobalIndex;
using cheats_tools::settings::sameValue;

namespace
{
    constexpr auto FROM_KEY = "globals.from";
    constexpr auto SHOW_KEY = "globals.show";
}

namespace cheats_tools::areas::developer::settings
{
    /**
     * The whole page in one scrolling pane (ui::FilteredList): the filters at the top as the list's lead, then the
     * globals. The row whose value is typed is drawn wherever it is, as its text input needs.
     */
    std::optional<ui::PointedRow> GlobalsView::draw(const float width, const float height)
    {
        const auto index = _host.index();
        return _browser.draw(width,
            height,
            { .id = "GlobalRows",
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
                        return drawGlobal(*index, row);
                    } });
    }

    /**
     * Keeps the panel's query, so the page shows only the globals it finds, and answers how many of every plugin and
     * value match it, which the area list counts.
     */
    std::size_t GlobalsView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("GlobalsView::search");
        return _browser.search(query, [&] {
            const auto index = _host.index();
            return index ? index->find(std::nullopt, query).size() : 0;
        });
    }

    /**
     * The page is shown: opened by a search, it shows what the search found in every plugin, as the area list counted
     * it.
     */
    void GlobalsView::shown(const bool searching)
    {
        if (searching) {
            _plugin.reset();
            _shown = GlobalsShown::All;
        }
        _browser.markStale();
    }

    void GlobalsView::setSource(const std::optional<std::size_t> plugin)
    {
        _plugin = plugin;
        _browser.markStale();
    }

    void GlobalsView::setShown(const GlobalsShown shown)
    {
        _shown = shown;
        _browser.markStale();
    }

    /**
     * Whether a choice of Show has a global, by its value now.
     */
    bool GlobalsView::isShown(const Global& global, const GlobalsShown shown) const
    {
        const float value = _host.value(global);
        const bool zero = sameValue(value, 0.0f);
        switch (shown) {
        case GlobalsShown::Switches:
            return zero || sameValue(value, 1.0f);
        case GlobalsShown::NotZero:
            return !zero;
        case GlobalsShown::Changed:
            return _host.start(global).has_value();
        default:
            return true;
        }
    }

    /**
     * Takes the page's globals again, by their values now, and the options of From and Show with their counts: each
     * plugin with globals Show has, the one chosen always, and every choice of Show. A row stays until the next time,
     * as a value changed under the ray may no longer be one Show has.
     */
    void GlobalsView::refresh(const GlobalIndex& index)
    {
        const auto& globals = index.globals();
        std::vector<std::size_t> ofPlugin(index.plugins().size(), 0);
        std::array<std::size_t, GLOBALS_SHOWN_IDS.size()> ofShown{};
        std::size_t total = 0;
        for (const auto& global : globals) {
            if (isShown(global, _shown)) {
                ++ofPlugin[global.plugin];
                ++total;
            }
            if (!_plugin || global.plugin == *_plugin) {
                for (std::size_t shown = 0; shown < ofShown.size(); ++shown) {
                    ofShown[shown] += isShown(global, static_cast<GlobalsShown>(shown)) ? 1 : 0;
                }
            }
        }
        _sourceOptions.assign(1, std::nullopt);
        _sourceNames.assign(1, common::text("globals.source.all"));
        _sourceCounts.assign(1, std::to_string(total));
        for (const auto plugin : index.sources()) {
            if (ofPlugin[plugin] > 0 || plugin == _plugin) {
                _sourceOptions.emplace_back(plugin);
                _sourceNames.push_back(index.plugins()[plugin]);
                _sourceCounts.push_back(std::to_string(ofPlugin[plugin]));
            }
        }
        _shownNames.clear();
        _shownCounts.clear();
        for (std::size_t shown = 0; shown < ofShown.size(); ++shown) {
            _shownNames.push_back(common::text("globals.show." + std::string(GLOBALS_SHOWN_IDS[shown])));
            _shownCounts.push_back(std::to_string(ofShown[shown]));
        }

        _listed = index.find(_plugin, _browser.query());
        std::erase_if(_listed, [&](const std::size_t place) {
            return !isShown(globals[place], _shown);
        });
        std::vector<ui::ListSection> sections;
        if (!_listed.empty()) {
            sections.push_back({ .id = "globals", .name = common::text("page.developer.globals"), .count = _listed.size(), .rows = _listed.size() });
        }
        _browser.list().setSections(std::move(sections), ui::Headings::None);
    }

    /**
     * What stands above the globals: the heading, what the filters choose ("Fallout4.esm · Not zero"), then From and
     * Show, each its options with their counts, a rule after the first.
     */
    ui::FilterLead GlobalsView::lead()
    {
        const auto found = std::ranges::find(_sourceOptions, _plugin);
        const auto source = found == _sourceOptions.end() ? 0 : static_cast<std::size_t>(found - _sourceOptions.begin());
        const auto shown = static_cast<std::size_t>(_shown);
        ui::FilterLead lead{ .heading = std::format("{} \xC2\xB7 {}", _sourceNames[source], _shown == GlobalsShown::All ? common::text("globals.heading.all") : _shownNames[shown]),
            .listed = _listed.size() };
        lead.choices.push_back({ .key = FROM_KEY,
            .names = { _sourceNames.begin(), _sourceNames.end() },
            .chosen = source,
            .counts = { _sourceCounts.begin(), _sourceCounts.end() },
            .ruleAfter = 0,
            .help = common::text("globals.from.help"),
            .pick = [this](const std::size_t option) {
                setSource(_sourceOptions[option]);
            } });
        lead.choices.push_back({ .key = SHOW_KEY,
            .names = { _shownNames.begin(), _shownNames.end() },
            .chosen = shown,
            .counts = { _shownCounts.begin(), _shownCounts.end() },
            .ruleAfter = 0,
            .help = common::text("globals.show.help"),
            .pick = [this](const std::size_t option) {
                setShown(static_cast<GlobalsShown>(option));
            } });
        return lead;
    }

    /**
     * A global's row: its editor ID, what of it the search found, and its value, as Off and On while Show lists the
     * switches, else as a slider in whole steps while it is a whole number; and Reset while it is changed. The help line
     * has its form ID and plugin, what a save and a load do to a change, and the value from before.
     */
    std::optional<ui::PointedRow> GlobalsView::drawGlobal(const GlobalIndex& index, const std::size_t row)
    {
        const auto& global = index.globals()[_listed[row]];
        const auto& plugin = index.plugins()[global.plugin];
        const auto key = std::format("{}:0x{:X}", plugin, global.localId);
        const actions::FormRef form{ .plugin = plugin, .localId = global.localId };
        const float value = _host.value(global);
        const auto start = _host.start(global);
        const auto found = ui::foundInIdentifier(_browser.query(), global.editorId);
        const bool isSwitch = sameValue(value, 0.0f) || sameValue(value, 1.0f);
        const auto drawn = _typed.draw({ .key = key,
                                           .name = global.editorId,
                                           .found = found,
                                           .mark = _results.mark(key),
                                           .value = value,
                                           .start = start ? std::optional<cheats_tools::settings::SettingValue>(*start) : std::nullopt,
                                           .asSwitch = _shown == GlobalsShown::Switches && isSwitch,
                                           .wholeSteps = true },
            { 0, row });
        if (drawn.set) {
            _host.run(SET_GLOBAL, { { "global", form }, { actions::VALUE_PARAM, std::get<float>(*drawn.set) } }, ui::keepRefusal(_results, key));
        } else if (drawn.reset) {
            _host.run(RESET_GLOBAL, { { "global", form } }, ui::keepRefusal(_results, key));
        }
        _results.follow(key, drawn.hovered);
        if (!drawn.hovered) {
            return std::nullopt;
        }
        const auto startText = start ? cheats_tools::settings::valueText(*start) : std::string();
        if (drawn.onReset) {
            return ui::PointedRow{ .text = common::text("values.reset"), .help = common::formatText("values.reset.help", global.editorId, startText) };
        }
        auto help = common::formatText(global.constant ? "globals.row.constant.help" : "globals.row.help", std::format("{:08X}", global.formId), plugin);
        if (start) {
            help += " " + common::formatText("values.was", startText);
        }
        ui::PointedRow pointed{ .text = global.editorId, .help = std::move(help) };
        _results.tell(key, pointed);
        return pointed;
    }
}
