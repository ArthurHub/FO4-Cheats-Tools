#include "SettingsView.h"

#include <array>
#include <format>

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
     * An option's place in a choice whose first option is every one.
     */
    template <typename Enum>
    std::size_t placeOf(const std::optional<Enum> chosen)
    {
        return chosen ? static_cast<std::size_t>(*chosen) + 1 : 0;
    }

    /**
     * The option at a place of such a choice, none for every one.
     */
    template <typename Enum>
    std::optional<Enum> optionAt(const std::size_t place)
    {
        return place == 0 ? std::nullopt : std::optional(static_cast<Enum>(place - 1));
    }

    /**
     * The texts of counts, before them their sum's.
     */
    template <std::size_t N>
    std::vector<std::string> countTexts(const std::array<std::size_t, N>& counts)
    {
        std::vector<std::string> texts{ "" };
        std::size_t sum = 0;
        for (const auto count : counts) {
            texts.push_back(std::to_string(count));
            sum += count;
        }
        texts.front() = std::to_string(sum);
        return texts;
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
        _sourceNames.assign(1, common::text("settings.source.all"));
        for (const auto id : SETTING_SOURCE_IDS) {
            _sourceNames.push_back(common::text("settings.source." + std::string(id)));
        }
        _sourceCounts = countTexts(ofSource);
        _kindNames.assign(1, common::text("settings.type.all"));
        for (const auto id : SETTING_KIND_IDS) {
            _kindNames.push_back(common::text("settings.type." + std::string(id)));
        }
        _kindCounts = countTexts(ofKind);
        _shownNames = { common::text("settings.show.all"), common::text("settings.show.changed") };
        _shownCounts = { std::to_string(ofShown[0]), std::to_string(ofShown[1]) };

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
            sections.push_back({ .id = id, .name = _sourceNames[place + 1], .count = places.size(), .rows = places.size() });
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
        const auto source = placeOf(_source);
        const auto kind = placeOf(_kind);
        auto heading = std::format("{} \xC2\xB7 {}",
            _source ? _sourceNames[source] : common::text("settings.heading.allSources"),
            _kind ? _kindNames[kind] : common::text("settings.heading.allTypes"));
        if (_changedOnly) {
            heading += " \xC2\xB7 " + _shownNames[1];
        }
        ui::FilterLead lead{ .heading = std::move(heading), .listed = _listed };
        const auto add = [&lead](const char* key,
                             const std::vector<std::string>& names,
                             const std::vector<std::string>& counts,
                             const std::size_t chosen,
                             std::function<void(std::size_t)>
                                 pick) {
            lead.choices.push_back({ .key = key,
                .names = { names.begin(), names.end() },
                .chosen = chosen,
                .counts = { counts.begin(), counts.end() },
                .ruleAfter = 0,
                .help = common::text(std::string(key) + ".help"),
                .pick = std::move(pick) });
        };
        add(SOURCE_KEY, _sourceNames, _sourceCounts, source, [this](const std::size_t option) {
            setSource(optionAt<SettingSource>(option));
        });
        add(KIND_KEY, _kindNames, _kindCounts, kind, [this](const std::size_t option) {
            setKind(optionAt<SettingKind>(option));
        });
        add(SHOW_KEY, _shownNames, _shownCounts, _changedOnly ? 1 : 0, [this](const std::size_t option) {
            setChangedOnly(option == 1);
        });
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
