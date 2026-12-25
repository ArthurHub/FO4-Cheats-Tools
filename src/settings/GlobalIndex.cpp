#include "GlobalIndex.h"

#include <utility>

namespace cheats_tools::settings
{
    /**
     * The globals by editor ID, case ignored as the search folds it, those of one editor ID in load order.
     */
    GlobalIndex::GlobalIndex(std::vector<std::string> plugins, std::vector<Global> globals)
        : _plugins(std::move(plugins)),
          _globals(std::move(globals))
    {
        search::sortByIdentifier(_globals, &Global::editorId, &Global::formId);
        std::vector<bool> has(_plugins.size(), false);
        for (const auto& global : _globals) {
            _words.push_back(search::foldedIdentifier(global.editorId));
            if (global.plugin < has.size()) {
                has[global.plugin] = true;
            }
        }
        for (std::size_t plugin = 0; plugin < has.size(); ++plugin) {
            if (has[plugin]) {
                _sources.push_back(plugin);
            }
        }
    }

    /**
     * The places of the globals of a plugin, any with none, that a query finds: every word of it starting a word of the
     * editor ID or the editor ID itself, or the whole of it the form ID or the form ID within the plugin.
     */
    std::vector<std::size_t> GlobalIndex::find(const std::optional<std::size_t> plugin, const search::SearchQuery& query) const
    {
        const auto formId = search::formIdQuery(query.text());
        std::vector<std::size_t> found;
        for (std::size_t place = 0; place < _globals.size(); ++place) {
            const auto& global = _globals[place];
            if ((!plugin || global.plugin == *plugin) &&
                (query.empty() || search::matches(query, _words[place]) || (formId && (*formId == global.formId || *formId == global.localId)))) {
                found.push_back(place);
            }
        }
        return found;
    }
}
