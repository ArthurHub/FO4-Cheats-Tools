#include "RecordIndex.h"

#include <utility>

namespace cheats_tools::records
{
    /**
     * The records by editor ID, case ignored as the search folds it, those of one editor ID in load order.
     */
    RecordIndex::RecordIndex(std::vector<std::string> plugins, std::vector<ListedRecord> records)
        : _plugins(std::move(plugins)),
          _records(std::move(records))
    {
        search::sortByIdentifier(_records, &ListedRecord::editorId, &ListedRecord::formId);
        std::vector<bool> has(_plugins.size(), false);
        for (const auto& record : _records) {
            _words.push_back(search::foldedIdentifier(record.editorId));
            _names.push_back(search::FoldedName(record.name));
            if (record.plugin < has.size()) {
                has[record.plugin] = true;
            }
        }
        for (std::size_t plugin = 0; plugin < has.size(); ++plugin) {
            if (has[plugin]) {
                _sources.push_back(plugin);
            }
        }
    }

    /**
     * The places of the records of a plugin, any with none, that a query finds: every word of it starting a word of the
     * editor ID or the editor ID itself, or a word of the name, or the whole of it the form ID or the form ID within the
     * plugin.
     */
    std::vector<std::size_t> RecordIndex::find(const std::optional<std::size_t> plugin, const search::SearchQuery& query) const
    {
        const auto formId = search::formIdQuery(query.text());
        std::vector<std::size_t> found;
        for (std::size_t place = 0; place < _records.size(); ++place) {
            const auto& record = _records[place];
            if ((!plugin || record.plugin == *plugin) && (query.empty() || search::matches(query, _words[place]) || search::matches(query, _names[place]) ||
                                                             (formId && (*formId == record.formId || *formId == record.localId)))) {
                found.push_back(place);
            }
        }
        return found;
    }
}
