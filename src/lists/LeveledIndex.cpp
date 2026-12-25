#include "LeveledIndex.h"

#include <algorithm>
#include <format>
#include <utility>

namespace cheats_tools::lists
{
    /**
     * The lists by editor ID, case ignored as the search folds it, those of one editor ID in load order.
     */
    LeveledIndex::LeveledIndex(std::vector<std::string> plugins, std::vector<LeveledList> lists)
        : _plugins(std::move(plugins)),
          _lists(std::move(lists))
    {
        search::sortByIdentifier(_lists, &LeveledList::editorId, &LeveledList::formId);
        std::vector<bool> has(_plugins.size(), false);
        for (const auto& list : _lists) {
            _words.push_back(search::foldedIdentifier(list.editorId));
            if (list.plugin < has.size()) {
                has[list.plugin] = true;
            }
        }
        for (std::size_t plugin = 0; plugin < has.size(); ++plugin) {
            if (has[plugin]) {
                _sources.push_back(plugin);
            }
        }
    }

    bool LeveledIndex::isIn(const LeveledList& list, const std::optional<std::size_t> plugin, const std::optional<ListKind> kind) const
    {
        return (!plugin || list.plugin == *plugin) && (!kind || list.kind == *kind);
    }

    /**
     * The places of the lists of a plugin and a kind, any with none, that a query finds: every word of it starting a word
     * of the editor ID or the editor ID itself, or the whole of it the form ID or the form ID within the plugin.
     */
    std::vector<std::size_t> LeveledIndex::find(const std::optional<std::size_t> plugin, const std::optional<ListKind> kind, const search::SearchQuery& query) const
    {
        const auto formId = search::formIdQuery(query.text());
        std::vector<std::size_t> found;
        for (std::size_t place = 0; place < _lists.size(); ++place) {
            const auto& list = _lists[place];
            if (isIn(list, plugin, kind) && (query.empty() || search::matches(query, _words[place]) || (formId && (*formId == list.formId || *formId == list.localId)))) {
                found.push_back(place);
            }
        }
        return found;
    }

    std::size_t LeveledIndex::count(const std::optional<std::size_t> plugin, const std::optional<ListKind> kind) const
    {
        return static_cast<std::size_t>(std::ranges::count_if(_lists, [&](const LeveledList& list) {
            return isIn(list, plugin, kind);
        }));
    }

    std::optional<std::size_t> LeveledIndex::byForm(const std::uint32_t formId) const
    {
        const auto found = std::ranges::find(_lists, formId, &LeveledList::formId);
        return found == _lists.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - _lists.begin()));
    }

    /**
     * A list's entries from the lowest level, those of one level in the list's order.
     */
    std::vector<LeveledEntry> byLevel(std::vector<LeveledEntry> entries)
    {
        std::ranges::stable_sort(entries, {}, &LeveledEntry::level);
        return entries;
    }

    /**
     * What a roll gave as its result tells it, the most of a thing first: "24 .38 Round, 2 Stimpak"; past `limit` things
     * the rest left to `more`. Empty for nothing.
     */
    std::string givenText(const std::vector<Given>& given, const std::size_t limit, const std::string& more)
    {
        auto sorted = given;
        std::ranges::stable_sort(sorted, std::ranges::greater{}, &Given::count);
        std::string text;
        for (std::size_t place = 0; place < sorted.size() && place < limit; ++place) {
            text += std::format("{}{} {}", text.empty() ? "" : ", ", sorted[place].count, sorted[place].name);
        }
        return sorted.size() > limit ? text + ", " + more : text;
    }
}
