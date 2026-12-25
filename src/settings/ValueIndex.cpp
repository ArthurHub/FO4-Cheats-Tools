#include "ValueIndex.h"

#include <utility>

namespace cheats_tools::settings
{
    /**
     * The values by editor ID, case ignored as the search folds it, those of one editor ID in load order.
     */
    ValueIndex::ValueIndex(std::vector<std::string> plugins, std::vector<ListedValue> values)
        : _plugins(std::move(plugins)),
          _values(std::move(values))
    {
        search::sortByIdentifier(_values, &ListedValue::editorId, &ListedValue::formId);
        std::vector<bool> has(_plugins.size(), false);
        for (const auto& value : _values) {
            _words.push_back(search::foldedIdentifier(value.editorId));
            _names.push_back(search::FoldedName(value.name));
            if (value.plugin < has.size()) {
                has[value.plugin] = true;
            }
        }
        for (std::size_t plugin = 0; plugin < has.size(); ++plugin) {
            if (has[plugin]) {
                _sources.push_back(plugin);
            }
        }
    }

    /**
     * The places of the values of a plugin, any with none, that a query finds: every word of it starting a word of the
     * editor ID or the editor ID itself, or a word of the name, or the whole of it the form ID or the form ID within the
     * plugin.
     */
    std::vector<std::size_t> ValueIndex::find(const std::optional<std::size_t> plugin, const search::SearchQuery& query) const
    {
        const auto formId = search::formIdQuery(query.text());
        std::vector<std::size_t> found;
        for (std::size_t place = 0; place < _values.size(); ++place) {
            const auto& value = _values[place];
            if ((!plugin || value.plugin == *plugin) && (query.empty() || search::matches(query, _words[place]) || search::matches(query, _names[place]) ||
                                                            (formId && (*formId == value.formId || *formId == value.localId)))) {
                found.push_back(place);
            }
        }
        return found;
    }
}
