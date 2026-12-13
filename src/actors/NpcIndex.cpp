#include "NpcIndex.h"

#include <algorithm>
#include <cctype>
#include <numeric>
#include <unordered_set>

namespace
{
    /**
     * Whether two plugin file names are the same, case ignored, as Windows compares file names.
     */
    bool samePlugin(const std::string_view a, const std::string_view b)
    {
        return std::ranges::equal(a, b, [](const char x, const char y) {
            return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
        });
    }
}

namespace cheats_tools::actors
{
    /**
     * Builds the index: the records sorted by name as the search folds it (case and accents ignored), those of one name
     * the leveled first, then in load order and by form ID; the Common NPCs' groups (setCommonGroups); and the
     * sources: Common NPCs, All plugins, then each plugin with NPCs in load order.
     */
    NpcIndex::NpcIndex(std::vector<std::string> plugins, std::vector<NpcEntry> entries, const std::vector<CommonGroupDef>& groups)
        : _plugins(std::move(plugins))
    {
        std::vector<search::FoldedName> names;
        names.reserve(entries.size());
        for (const auto& entry : entries) {
            names.emplace_back(entry.name);
        }
        std::vector<std::size_t> order(entries.size());
        std::iota(order.begin(), order.end(), std::size_t{ 0 });
        std::ranges::stable_sort(order, [&](const std::size_t a, const std::size_t b) {
            if (names[a] != names[b]) {
                return names[a] < names[b];
            }
            if (entries[a].leveled != entries[b].leveled) {
                return entries[a].leveled;
            }
            if (entries[a].plugin != entries[b].plugin) {
                return entries[a].plugin < entries[b].plugin;
            }
            return entries[a].localId < entries[b].localId;
        });
        _entries.reserve(entries.size());
        _names.reserve(entries.size());
        _nameIds.reserve(entries.size());
        for (const auto place : order) {
            const bool sameName = !_names.empty() && names[place] == _names.back();
            _nameIds.push_back(_nameIds.empty() ? 0 : _nameIds.back() + (sameName ? 0 : 1));
            _entries.push_back(std::move(entries[place]));
            _names.push_back(std::move(names[place]));
        }

        setCommonGroups(groups);

        _sources.push_back({ .kind = NpcSource::Kind::Common });
        _sources.push_back({ .kind = NpcSource::Kind::AllPlugins });
        std::vector<bool> hasNpcs(_plugins.size(), false);
        for (const auto& entry : _entries) {
            if (entry.plugin < hasNpcs.size()) {
                hasNpcs[entry.plugin] = true;
            }
        }
        for (std::size_t plugin = 0; plugin < _plugins.size(); ++plugin) {
            if (hasNpcs[plugin]) {
                _sources.push_back({ .kind = NpcSource::Kind::Plugin, .plugin = plugin });
            }
        }
    }

    /**
     * Sets the Common NPCs' groups, as the file names them, against the records: an NPC the load order lacks left out
     * and counted, and a group left with none left out, as a DLC's group without the DLC. Counts a change, so the lists
     * taken from the index are taken again.
     */
    void NpcIndex::setCommonGroups(const std::vector<CommonGroupDef>& groups)
    {
        _groups.clear();
        _commonMissing = 0;
        for (const auto& def : groups) {
            CommonGroup group{ .name = def.name };
            for (const auto& ref : def.npcs) {
                if (const auto place = findForm(ref.plugin, ref.localId)) {
                    group.npcs.push_back(*place);
                } else {
                    ++_commonMissing;
                }
            }
            if (!group.npcs.empty()) {
                _groups.push_back(std::move(group));
            }
        }
        ++_revision;
    }

    /**
     * Sets what the index lists, counting a change so the lists taken from it are taken again.
     */
    void NpcIndex::setOptions(const Options& options)
    {
        if (options != _options) {
            _options = options;
            ++_revision;
        }
    }

    /**
     * Whether a query finds a record: an empty query every one, else every word of it starting a word of the name, or
     * the whole query a form ID (search::formIdQuery, given as `formId`) that is the record's form ID or its form ID
     * within its plugin.
     */
    bool NpcIndex::foundBy(const std::size_t place, const search::SearchQuery& query, const std::optional<std::uint32_t> formId) const
    {
        const auto& entry = _entries[place];
        return query.empty() || search::matches(query, _names[place]) || (formId && (*formId == entry.formId || *formId == entry.localId));
    }

    /**
     * Whether a record is in a source (the Common NPCs' groups, every plugin, or its own plugin) and of a type, any
     * type with none.
     */
    bool NpcIndex::isIn(const std::size_t place, const std::size_t source, const std::optional<NpcType> type) const
    {
        if (source >= _sources.size() || place >= _entries.size()) {
            return false;
        }
        const auto& entry = _entries[place];
        if (type && entry.type != *type) {
            return false;
        }
        switch (const auto& from = _sources[source]; from.kind) {
        case NpcSource::Kind::Common:
            return std::ranges::any_of(_groups, [&](const CommonGroup& group) {
                return std::ranges::find(group.npcs, place) != group.npcs.end();
            });
        case NpcSource::Kind::Plugin:
            return entry.plugin == from.plugin;
        default:
            return true;
        }
    }

    /**
     * How many NPCs a source lists of a type (any type with none), as find lists them with no query.
     */
    std::size_t NpcIndex::count(const std::size_t source, const std::optional<NpcType> type) const
    {
        return find(source, type, search::SearchQuery()).size();
    }

    /**
     * The places of a source's NPCs of a type (any type with none) that the query finds (`foundBy`), every one with an
     * empty query. The Common NPCs in their groups' order, each once, every record they name. Any other source in name order,
     * while the options say so and `everyRecord` is off only the first of each name in the source and the type: the
     * leveled one, then the first in load order.
     */
    std::vector<std::size_t> NpcIndex::find(const std::size_t source, const std::optional<NpcType> type, const search::SearchQuery& query, const bool everyRecord) const
    {
        std::vector<std::size_t> found;
        if (source >= _sources.size()) {
            return found;
        }
        if (_sources[source].kind == NpcSource::Kind::Common) {
            std::unordered_set<std::size_t> seen;
            for (const auto& group : findCommon(type, query)) {
                for (const auto place : group) {
                    if (seen.insert(place).second) {
                        found.push_back(place);
                    }
                }
            }
            return found;
        }
        const auto formId = query.empty() ? std::nullopt : search::formIdQuery(query.text());
        for (std::size_t place = 0; place < _entries.size(); ++place) {
            if (_options.oneOfEachName && !everyRecord && !found.empty() && _nameIds[found.back()] == _nameIds[place]) {
                continue;
            }
            if (isIn(place, source, type) && foundBy(place, query, formId)) {
                found.push_back(place);
            }
        }
        return found;
    }

    /**
     * The Common NPCs of a type (any type with none) that the query finds (`foundBy`), a list per group in the index's
     * groups, empty for a group with none.
     */
    std::vector<std::vector<std::size_t>> NpcIndex::findCommon(const std::optional<NpcType> type, const search::SearchQuery& query) const
    {
        std::vector<std::vector<std::size_t>> found(_groups.size());
        const auto formId = query.empty() ? std::nullopt : search::formIdQuery(query.text());
        for (std::size_t group = 0; group < _groups.size(); ++group) {
            for (const auto place : _groups[group].npcs) {
                if ((!type || _entries[place].type == *type) && foundBy(place, query, formId)) {
                    found[group].push_back(place);
                }
            }
        }
        return found;
    }

    /**
     * How many records of the load order have a record's name, case and accents ignored, for the help line.
     */
    std::size_t NpcIndex::sameNameCount(const std::size_t place) const
    {
        if (place >= _entries.size()) {
            return 0;
        }
        auto first = place;
        while (first > 0 && _nameIds[first - 1] == _nameIds[place]) {
            --first;
        }
        auto last = place;
        while (last + 1 < _entries.size() && _nameIds[last + 1] == _nameIds[place]) {
            ++last;
        }
        return last - first + 1;
    }

    /**
     * Whether a record is the first of its name, the one All plugins lists of it with every type while the options list
     * one of each name.
     */
    bool NpcIndex::isFirstOfName(const std::size_t place) const
    {
        return place < _entries.size() && (place == 0 || _nameIds[place - 1] != _nameIds[place]);
    }

    /**
     * A record by its plugin's file name, case ignored, and its form ID within the plugin.
     */
    std::optional<std::size_t> NpcIndex::findForm(const std::string_view plugin, const std::uint32_t localId) const
    {
        for (std::size_t place = 0; place < _entries.size(); ++place) {
            const auto& entry = _entries[place];
            if (entry.localId == localId && entry.plugin < _plugins.size() && samePlugin(_plugins[entry.plugin], plugin)) {
                return place;
            }
        }
        return std::nullopt;
    }

    /**
     * A source by its id: common, all, or a plugin's file name, case ignored.
     */
    std::optional<std::size_t> NpcIndex::sourceById(const std::string_view id) const
    {
        for (std::size_t source = 0; source < _sources.size(); ++source) {
            if (samePlugin(sourceId(source), id)) {
                return source;
            }
        }
        return std::nullopt;
    }

    std::string NpcIndex::sourceId(const std::size_t source) const
    {
        if (source >= _sources.size()) {
            return {};
        }
        switch (const auto& from = _sources[source]; from.kind) {
        case NpcSource::Kind::Common:
            return std::string(COMMON_SOURCE);
        case NpcSource::Kind::AllPlugins:
            return std::string(ALL_SOURCE);
        default:
            return _plugins[from.plugin];
        }
    }

    /**
     * A type by its id (humans, ghouls, ...); none for any other, all included.
     */
    std::optional<NpcType> npcTypeById(const std::string_view id)
    {
        const auto found = std::ranges::find(NPC_TYPE_IDS, id);
        if (found == NPC_TYPE_IDS.end()) {
            return std::nullopt;
        }
        return static_cast<NpcType>(found - NPC_TYPE_IDS.begin());
    }
}
