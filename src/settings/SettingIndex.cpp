#include "SettingIndex.h"

#include <utility>

namespace cheats_tools::settings
{
    /**
     * The kind of a setting by the first letter of its name, as the engine tells it (RE::Setting::GetType): a character's
     * is a whole number. None for a name of no kind.
     */
    std::optional<SettingKind> settingKind(const std::string_view name)
    {
        switch (name.empty() ? '\0' : name.front()) {
        case 'f':
            return SettingKind::Decimal;
        case 'i':
        case 'u':
        case 'c':
        case 'h':
            return SettingKind::Whole;
        case 'b':
            return SettingKind::Switch;
        case 's':
        case 'S':
            return SettingKind::Text;
        case 'r':
        case 'a':
            return SettingKind::Color;
        default:
            return std::nullopt;
        }
    }

    /**
     * The settings by name, case ignored as the search folds it.
     */
    SettingIndex::SettingIndex(std::vector<Setting> settings)
        : _settings(std::move(settings))
    {
        search::sortByIdentifier(_settings, &Setting::name, &Setting::source);
        for (const auto& setting : _settings) {
            _words.push_back(search::foldedIdentifier(setting.name));
        }
    }

    /**
     * The places of the settings of a source and a kind, any with none, that a query finds: every word of it starting a
     * word of the name or the name itself.
     */
    std::vector<std::size_t> SettingIndex::find(const std::optional<SettingSource> source, const std::optional<SettingKind> kind, const search::SearchQuery& query) const
    {
        std::vector<std::size_t> found;
        for (std::size_t place = 0; place < _settings.size(); ++place) {
            const auto& setting = _settings[place];
            if ((!source || setting.source == *source) && (!kind || setting.kind == *kind) && (query.empty() || search::matches(query, _words[place]))) {
                found.push_back(place);
            }
        }
        return found;
    }
}
