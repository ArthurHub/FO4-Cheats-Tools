#include "SettingsView.h"

#include <array>
#include <format>
#include <numeric>

#include "GameValues.h"
#include "core/common/Texts.h"
#include "core/perf/Perf.h"

using cheats_tools::settings::Setting;
using cheats_tools::settings::SETTING_KIND_IDS;
using cheats_tools::settings::SETTING_SOURCE_IDS;
using cheats_tools::settings::SettingIndex;
using cheats_tools::settings::SettingKind;
using cheats_tools::settings::SettingSource;

namespace
{
    constexpr auto SOURCE_KEY = "settings.source";
    constexpr auto KIND_KEY = "settings.type";
    constexpr auto SHOW_KEY = "settings.show";

    /**
     * Takes a choice's options again: every one with the sum of the counts, a rule, then each of an enumeration's ids by
     * its place, with its count.
     */
    template <typename Enum, std::size_t N>
    void takeOptions(cheats_tools::ui::FilterOptions<std::optional<Enum>>& options, const std::string& key, const std::array<std::string_view, N>& ids,
        const std::array<std::size_t, N>& counts)
    {
        options.clear();
        options.add(std::nullopt, common::text(key + ".all"), std::accumulate(counts.begin(), counts.end(), std::size_t{ 0 }));
        options.addRule();
        for (std::size_t place = 0; place < N; ++place) {
            options.add(static_cast<Enum>(place), common::text(key + "." + std::string(ids[place])), counts[place]);
        }
    }
}

namespace cheats_tools::areas::developer::settings
{
    /**
     * The whole page in one scrolling pane (ui::FilteredList): the filters at the top as the list's lead, then the
     * settings. The row whose value is typed is drawn wherever it is, as its text input needs.
     */
    std::optional<ui::PointedRow> SettingsView::draw(const float width, const float height)
    {
        const auto index = _host.index();
        return _browser.draw(width,
            height,
            { .id = "SettingRows",
                .index = index,
                .refresh =
                    [&] {
                        refresh(*index);
                    },
                .countEverywhere =
                    [&] {
                        return index->find(std::nullopt, std::nullopt, _browser.query()).size();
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
                    [&](const std::size_t section, const std::size_t row, float) {
                        return drawSetting(index->settings()[_sections[section].second[row]], { section, row });
                    } });
    }

    /**
     * Keeps the panel's query, so the page shows only the settings it finds, and answers how many of every source and
     * type match it, which the area list counts.
     */
    std::size_t SettingsView::search(const search::SearchQuery& query)
    {
        F4CF_PERF_SCOPE("SettingsView::search");
        return _browser.search(query, [&] {
            const auto index = _host.index();
            return index ? index->find(std::nullopt, std::nullopt, query).size() : 0;
        });
    }

    /**
     * The page is shown: opened by a search, it shows what the search found in every source and type, as the area list
     * counted it.
     */
    void SettingsView::shown(const bool searching)
    {
        if (searching) {
            _source.reset();
            _kind.reset();
            _changedOnly = false;
        }
        _browser.markStale();
    }

    void SettingsView::setSource(const std::optional<SettingSource> source)
    {
        _source = source;
        _browser.markStale();
    }

    void SettingsView::setKind(const std::optional<SettingKind> kind)
    {
        _kind = kind;
        _browser.markStale();
    }

    void SettingsView::setChangedOnly(const bool changedOnly)
    {
        _changedOnly = changedOnly;
        _browser.markStale();
    }

    /**
     * Takes the page's settings again, in a section for each source that has any, and the options of the filters, each
     * with how many settings the two others leave it. A row stays until the next time, as a setting put back is no
     * longer a changed one.
     */
    void SettingsView::refresh(const SettingIndex& index)
    {
        const auto& settings = index.settings();
        std::array<std::size_t, SETTING_SOURCE_IDS.size()> ofSource{};
        std::array<std::size_t, SETTING_KIND_IDS.size()> ofKind{};
        std::array<std::size_t, 2> ofShown{};
        for (const auto& setting : settings) {
            const bool inSource = !_source || setting.source == *_source;
            const bool inKind = !_kind || setting.kind == *_kind;
            const bool changed = _host.start(setting).has_value();
            const bool inShown = !_changedOnly || changed;
            ofSource[static_cast<std::size_t>(setting.source)] += inKind && inShown ? 1 : 0;
            ofKind[static_cast<std::size_t>(setting.kind)] += inSource && inShown ? 1 : 0;
            ofShown[0] += inSource && inKind ? 1 : 0;
            ofShown[1] += inSource && inKind && changed ? 1 : 0;
        }
        takeOptions(_sources, SOURCE_KEY, SETTING_SOURCE_IDS, ofSource);
        takeOptions(_kinds, KIND_KEY, SETTING_KIND_IDS, ofKind);
        _shows.clear();
        _shows.add(false, common::text("settings.show.all"), ofShown[0]);
        _shows.addRule();
        _shows.add(true, common::text("settings.show.changed"), ofShown[1]);

        _sections.clear();
        _listed = 0;
        std::vector<ui::ListSection> sections;
        for (std::size_t place = 0; place < SETTING_SOURCE_IDS.size(); ++place) {
            const auto source = static_cast<SettingSource>(place);
            auto places = _source && *_source != source ? std::vector<std::size_t>() : index.find(source, _kind, _browser.query());
            if (_changedOnly) {
                std::erase_if(places, [&](const std::size_t at) {
                    return !_host.start(settings[at]);
                });
            }
            if (places.empty()) {
                continue;
            }
            const std::string id(SETTING_SOURCE_IDS[place]);
            _listed += places.size();
            sections.push_back({ .id = id, .name = _sources.nameOf(source), .count = places.size(), .rows = places.size() });
            _sections.emplace_back(id, std::move(places));
        }
        const auto headings = _sections.size() > 1 ? ui::Headings::Folding : ui::Headings::Plain;
        _browser.list().setSections(std::move(sections), headings);
    }

    /**
     * What stands above the settings: the heading, what the filters choose ("Game settings · Decimals"), then Source,
     * Type and Show, each its options with their counts, a rule after the first.
     */
    ui::FilterLead SettingsView::lead()
    {
        auto heading = std::format("{} \xC2\xB7 {}",
            _source ? _sources.nameOf(_source) : common::text("settings.heading.allSources"),
            _kind ? _kinds.nameOf(_kind) : common::text("settings.heading.allTypes"));
        if (_changedOnly) {
            heading += " \xC2\xB7 " + _shows.nameOf(true);
        }
        ui::FilterLead lead{ .heading = std::move(heading), .listed = _listed };
        lead.choices.push_back(_sources.choice(SOURCE_KEY, _source, common::text("settings.source.help"), [this](const auto chosen) {
            setSource(chosen);
        }));
        lead.choices.push_back(_kinds.choice(KIND_KEY, _kind, common::text("settings.type.help"), [this](const auto chosen) {
            setKind(chosen);
        }));
        lead.choices.push_back(_shows.choice(SHOW_KEY, _changedOnly, common::text("settings.show.help"), [this](const auto chosen) {
            setChangedOnly(chosen);
        }));
        return lead;
    }

    /**
     * A setting's row: its name, what of it the search found, and its value, edited where it is a game setting, with
     * Reset while the mod holds it at another than the game's. The help line has where it is kept, what a load does to
     * a change, a text whole, as its row may cut it, and the game's own value.
     */
    std::optional<ui::PointedRow> SettingsView::drawSetting(const Setting& setting, const ui::ListRow place)
    {
        const std::string source(SETTING_SOURCE_IDS[static_cast<std::size_t>(setting.source)]);
        // a name can be in the INI settings and in the preferences
        const auto key = source + ":" + setting.name;
        const auto start = _host.start(setting);
        const auto found = ui::foundInIdentifier(_browser.query(), setting.name);
        const auto value = _host.value(setting);
        const auto drawn =
            _typed.draw({ .key = key, .name = setting.name, .found = found, .mark = _results.mark(key), .value = value, .start = start, .readOnly = !setting.editable() }, place);
        if (drawn.set) {
            _host.run(SET_SETTING, { { "setting", setting.name }, { actions::VALUE_PARAM, cheats_tools::settings::valueText(*drawn.set) } }, ui::keepRefusal(_results, key));
        } else if (drawn.reset) {
            _host.run(RESET_SETTING, { { "setting", setting.name } }, ui::keepRefusal(_results, key));
        }
        _results.follow(key, drawn.hovered);
        if (!drawn.hovered) {
            return std::nullopt;
        }
        const auto startText = start ? cheats_tools::settings::valueText(*start) : std::string();
        if (drawn.onReset) {
            return ui::PointedRow{ .text = common::text("values.reset"), .help = common::formatText("values.reset.help", setting.name, startText) };
        }
        auto help = common::text(setting.source == SettingSource::Game && !setting.editable() ? "settings.row.color.help" : "settings.row." + source + ".help");
        if (const auto text = std::get_if<std::string>(&value); text && setting.kind == SettingKind::Text && !text->empty()) {
            help += " " + common::formatText("settings.row.text", *text);
        }
        if (start) {
            help += " " + common::formatText("values.was", startText);
        }
        ui::PointedRow pointed{ .text = setting.name, .help = std::move(help) };
        _results.tell(key, pointed);
        return pointed;
    }
}
