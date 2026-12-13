#include "ItemIndex.h"

#include <algorithm>
#include <numeric>
#include <ranges>
#include <tuple>
#include <utility>

namespace
{
    using namespace cheats_tools::items;

    /**
     * Whether two plugin file names are the same, as Windows compares file names: with no regard to the case of ASCII.
     */
    bool samePlugin(const std::string_view a, const std::string_view b)
    {
        const auto lower = [](const char c) {
            return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 0x20) : c;
        };
        return a.size() == b.size() && std::ranges::equal(a, b, {}, lower, lower);
    }

    /**
     * Whether a plugin file name comes before another by name, with no regard to the case of ASCII.
     */
    bool pluginNameBefore(const std::string_view a, const std::string_view b)
    {
        const auto lower = [](const char c) {
            return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 0x20) : c;
        };
        return std::ranges::lexicographical_compare(a, b, {}, lower, lower);
    }
}

namespace cheats_tools::items
{
    /**
     * A name without the sorting tags an item-sorting mod puts around it: each leading "[...]" and the spaces after it,
     * and a trailing "{{{...}}}", the components FallUI's sorter lists for its icons ("[Scrap] Wrench{{{Steel}}}" as
     * "Wrench"). A name that is nothing but tags is kept whole.
     */
    std::string_view withoutTag(const std::string_view name)
    {
        auto rest = name;
        if (rest.ends_with("}}}")) {
            if (const auto open = rest.rfind("{{{"); open != std::string_view::npos && open + 3 <= rest.size() - 3) {
                rest = rest.substr(0, open);
                rest.remove_suffix(rest.size() - std::min(rest.find_last_not_of(' ') + 1, rest.size()));
            }
        }
        while (rest.starts_with('[')) {
            const auto close = rest.find(']');
            if (close == std::string_view::npos) {
                break;
            }
            rest.remove_prefix(close + 1);
            rest.remove_prefix(std::min(rest.find_first_not_of(' '), rest.size()));
        }
        return rest.empty() ? name : rest;
    }

    /**
     * Builds the index from the game's scan: the plugins in load order, the groups in the order the Type list shows
     * them under their types, and the items in any order. An item of a plugin the list does not have is left out, and a
     * bit of a group the list does not have is cleared. The sources are All plugins, then each plugin with
     * items; the Type list is All, then each type followed by its groups. It starts with the default options.
     */
    ItemIndex::ItemIndex(std::vector<ItemPlugin> plugins, std::vector<ItemGroupDef> groups, std::vector<ItemEntry> entries)
        : _plugins(std::move(plugins)),
          _groups(std::move(groups))
    {
        if (_groups.size() > MAX_GROUPS) {
            _groups.resize(MAX_GROUPS);
        }
        const std::uint64_t groupBits = _groups.size() == MAX_GROUPS ? ~0ull : (1ull << _groups.size()) - 1;

        std::erase_if(entries, [this](const ItemEntry& entry) {
            return entry.plugin >= _plugins.size();
        });
        std::vector<search::FoldedName> names;
        std::vector<search::FoldedName> bareNames;
        names.reserve(entries.size());
        bareNames.reserve(entries.size());
        for (auto& entry : entries) {
            entry.groups &= groupBits;
            names.emplace_back(entry.name);
            bareNames.emplace_back(withoutTag(entry.name));
        }

        // in name order without the sorting tags, as the search folds it, whether the tags show or not; the same name in
        // load order, then by form ID, so the first of a name is the base item before a mod's or a quest's copy
        std::vector<std::size_t> order(entries.size());
        std::iota(order.begin(), order.end(), std::size_t{ 0 });
        std::ranges::sort(order, [&](const std::size_t a, const std::size_t b) {
            return std::tie(bareNames[a], entries[a].plugin, entries[a].formId) < std::tie(bareNames[b], entries[b].plugin, entries[b].formId);
        });
        _entries.reserve(entries.size());
        _names.reserve(entries.size());
        _bareNames.reserve(entries.size());
        _bareRanges.reserve(entries.size());
        _nameIds.reserve(entries.size());
        for (const auto place : order) {
            const bool sameName = !_bareNames.empty() && bareNames[place] == _bareNames.back();
            _nameIds.push_back(_nameIds.empty() ? 0 : _nameIds.back() + (sameName ? 0 : 1));
            const auto bare = withoutTag(entries[place].name);
            _bareRanges.emplace_back(static_cast<std::size_t>(bare.data() - entries[place].name.data()), bare.size());
            _entries.push_back(std::move(entries[place]));
            _names.push_back(std::move(names[place]));
            _bareNames.push_back(std::move(bareNames[place]));
        }
        _sources = { { .kind = ItemSource::Kind::AllPlugins } };
        std::vector<bool> hasItems(_plugins.size());
        for (const auto& entry : _entries) {
            hasItems[entry.plugin] = true;
        }
        _pluginSource.assign(_plugins.size(), 0);
        for (std::size_t plugin = 0; plugin < _plugins.size(); ++plugin) {
            if (hasItems[plugin]) {
                _pluginSource[plugin] = _sources.size();
                _sources.push_back({ .kind = ItemSource::Kind::Plugin, .plugin = plugin });
            }
        }

        _filters = { {} };
        _groupFilter.assign(_groups.size(), 0);
        for (const auto type : ITEM_TYPES) {
            _typeFilter[static_cast<std::size_t>(type)] = _filters.size();
            _filters.push_back({ .type = type });
            for (std::size_t group = 0; group < _groups.size(); ++group) {
                if (_groups[group].type == type) {
                    _groupFilter[group] = _filters.size();
                    _filters.push_back({ .type = type, .group = group });
                }
            }
        }
        countItems();
    }

    /**
     * The places of the sources in the order the From list shows them: All plugins first, then the plugins in load
     * order, or by name where the options say so, the case of ASCII aside.
     */
    std::vector<std::size_t> ItemIndex::sourcesInOrder() const
    {
        std::vector<std::size_t> order(_sources.size());
        std::iota(order.begin(), order.end(), std::size_t{ 0 });
        if (_options.pluginsByName && order.size() > 1) {
            std::ranges::stable_sort(order.begin() + 1, order.end(), [this](const std::size_t a, const std::size_t b) {
                return pluginNameBefore(_plugins[_sources[a].plugin].name, _plugins[_sources[b].plugin].name);
            });
        }
        return order;
    }

    /**
     * Takes options from the config, and counts the items again as they list them.
     */
    void ItemIndex::setOptions(const Options& options)
    {
        if (options == _options) {
            return;
        }
        _options = options;
        ++_revision;
        countItems();
    }

    /**
     * Counts the items of each source and filter as the options list them: each item adds to the few sources and
     * filters it is in, not to every pair, and with collapsed names only the first of its name in each pair does,
     * which holds as the items of a name are together.
     */
    void ItemIndex::countItems()
    {
        _counts.assign(_sources.size() * _filters.size(), 0);
        // the name counted last in each pair, plus one, so 0 is none
        std::vector<std::uint32_t> lastName(_options.collapseSameNames ? _counts.size() : 0, 0);
        std::vector<std::size_t> itsFilters;
        for (std::size_t place = 0; place < _entries.size(); ++place) {
            const auto& entry = _entries[place];
            if (hidden(entry)) {
                continue;
            }
            itsFilters = { 0, _typeFilter[static_cast<std::size_t>(entry.type)] };
            for (std::size_t group = 0; group < _groups.size(); ++group) {
                if ((entry.groups >> group & 1) != 0 && _groups[group].type == entry.type) {
                    itsFilters.push_back(_groupFilter[group]);
                }
            }
            for (const auto source : { std::size_t{ 0 }, _pluginSource[entry.plugin] }) {
                for (const auto filter : itsFilters) {
                    const auto pair = source * _filters.size() + filter;
                    if (_options.collapseSameNames) {
                        if (lastName[pair] == _nameIds[place] + 1) {
                            continue;
                        }
                        lastName[pair] = _nameIds[place] + 1;
                    }
                    ++_counts[pair];
                }
            }
        }
    }

    /**
     * An item's form ID within its plugin: the low 12 bits for a light plugin, else the low 24.
     */
    std::uint32_t ItemIndex::localId(const ItemEntry& entry) const
    {
        return entry.formId & (_plugins[entry.plugin].light ? 0xFFFu : 0xFFFFFFu);
    }

    /**
     * Whether the options leave an item out of every list: a data item while they hide those, a weapon or an armor the
     * player cannot get in normal play while they list only those. Other types keep theirs, as most keys, magazines
     * and bobbleheads are placed in the world, where no leveled list gives them.
     */
    bool ItemIndex::hidden(const ItemEntry& entry) const
    {
        const bool gear = entry.type == ItemType::Weapon || entry.type == ItemType::Armor;
        return (_options.hideData && entry.data) || (_options.obtainableOnly && gear && entry.unobtainable);
    }

    /**
     * Whether an item is in a source and a filter, and not one the options hide. A source or a filter out of range has
     * nothing.
     */
    bool ItemIndex::isIn(const ItemEntry& entry, const std::size_t source, const std::size_t filter) const
    {
        if (source >= _sources.size() || filter >= _filters.size() || hidden(entry)) {
            return false;
        }
        const auto& from = _sources[source];
        switch (from.kind) {
        case ItemSource::Kind::AllPlugins:
            break;
        case ItemSource::Kind::Plugin:
            if (entry.plugin != from.plugin) {
                return false;
            }
            break;
        }
        const auto& by = _filters[filter];
        if (by.type && entry.type != *by.type) {
            return false;
        }
        return !by.group || (entry.groups >> *by.group & 1) != 0;
    }

    /**
     * How many items a source has of a filter, counted when the index was built.
     */
    std::size_t ItemIndex::count(const std::size_t source, const std::size_t filter) const
    {
        if (source >= _sources.size() || filter >= _filters.size()) {
            return 0;
        }
        return _counts[source * _filters.size() + filter];
    }

    /**
     * The places of the items of a source and a filter that a query finds, in name order: every word of the query
     * starts a word of the name, or the whole query is a form ID (search::formIdQuery) that is the item's form ID or its
     * form ID within its plugin. An empty query matches every item, as the browser with no search shows them all. With
     * a slot (its bit, 0 for slot 30), only the items worn in it. With collapsed names, only the first of each name
     * among them, by load order and then form ID.
     */
    std::vector<std::size_t> ItemIndex::find(const std::size_t source, const std::size_t filter, const search::SearchQuery& query, const std::optional<std::size_t> slot) const
    {
        std::vector<std::size_t> found;
        const auto formId = query.empty() ? std::nullopt : search::formIdQuery(query.text());
        for (std::size_t place = 0; place < _entries.size(); ++place) {
            if (_options.collapseSameNames && !found.empty() && _nameIds[found.back()] == _nameIds[place]) {
                continue;
            }
            const auto& entry = _entries[place];
            if (slot && (*slot >= BIPED_SLOTS || (entry.slots >> *slot & 1) == 0)) {
                continue;
            }
            if (isIn(entry, source, filter) && (query.empty() || search::matches(query, _options.hideTags ? _bareNames[place] : _names[place]) ||
                                                   (formId && (*formId == entry.formId || *formId == localId(entry))))) {
                found.push_back(place);
            }
        }
        return found;
    }

    /**
     * How many items of a source and a filter each biped slot has, as find lists them with that slot: an item worn in
     * several slots counts in each, and with collapsed names only the first of its name in a slot does.
     */
    std::array<std::size_t, BIPED_SLOTS> ItemIndex::slotCounts(const std::size_t source, const std::size_t filter) const
    {
        std::array<std::size_t, BIPED_SLOTS> counts{};
        // the name counted last in each slot, plus one, so 0 is none
        std::array<std::uint32_t, BIPED_SLOTS> lastName{};
        for (std::size_t place = 0; place < _entries.size(); ++place) {
            const auto& entry = _entries[place];
            if (entry.slots == 0 || !isIn(entry, source, filter)) {
                continue;
            }
            for (std::size_t slot = 0; slot < BIPED_SLOTS; ++slot) {
                if ((entry.slots >> slot & 1) == 0 || (_options.collapseSameNames && lastName[slot] == _nameIds[place] + 1)) {
                    continue;
                }
                lastName[slot] = _nameIds[place] + 1;
                ++counts[slot];
            }
        }
        return counts;
    }

    /**
     * Every item of a filter in the whole load order, in name order, whatever the options: each item of a name and the
     * data items too, as a bulk add takes them (ten issues of a magazine are ten items). None for a filter out of range.
     */
    std::vector<std::size_t> ItemIndex::everyItem(const std::size_t filter) const
    {
        std::vector<std::size_t> found;
        if (filter >= _filters.size()) {
            return found;
        }
        const auto& by = _filters[filter];
        for (std::size_t place = 0; place < _entries.size(); ++place) {
            const auto& entry = _entries[place];
            if ((!by.type || entry.type == *by.type) && (!by.group || (entry.groups >> *by.group & 1) != 0)) {
                found.push_back(place);
            }
        }
        return found;
    }

    /**
     * The name of the item at a place as the panel shows it: without its sorting tag while the options hide tags.
     */
    std::string_view ItemIndex::name(const std::size_t place) const
    {
        if (place >= _entries.size()) {
            return {};
        }
        const std::string_view name = _entries[place].name;
        return _options.hideTags ? name.substr(_bareRanges[place].first, _bareRanges[place].second) : name;
    }

    /**
     * How many items of a source and a filter have the name of the item at a place, without its sorting tag, the item
     * among them: those its row stands for while names are collapsed. 0 for a place out of range.
     */
    std::size_t ItemIndex::sameNameCount(const std::size_t place, const std::size_t source, const std::size_t filter) const
    {
        if (place >= _entries.size()) {
            return 0;
        }
        auto first = place;
        while (first > 0 && _nameIds[first - 1] == _nameIds[place]) {
            --first;
        }
        std::size_t count = 0;
        for (auto at = first; at < _entries.size() && _nameIds[at] == _nameIds[place]; ++at) {
            count += isIn(_entries[at], source, filter) ? 1 : 0;
        }
        return count;
    }

    /**
     * The place of the item of a plugin, by its file name in any case, and its form ID within it, as an action's form
     * parameter names it. None for an item the index does not have.
     */
    std::optional<std::size_t> ItemIndex::findForm(const std::string_view plugin, const std::uint32_t localId) const
    {
        for (std::size_t place = 0; place < _entries.size(); ++place) {
            const auto& entry = _entries[place];
            if (this->localId(entry) == localId && samePlugin(_plugins[entry.plugin].name, plugin)) {
                return place;
            }
        }
        return std::nullopt;
    }

    /**
     * The place of a source by its id: `all`, or a plugin's file name in any case. None for a plugin with no items.
     */
    std::optional<std::size_t> ItemIndex::sourceById(const std::string_view id) const
    {
        for (std::size_t place = 0; place < _sources.size(); ++place) {
            const auto& source = _sources[place];
            if ((source.kind == ItemSource::Kind::AllPlugins && id == "all") || (source.kind == ItemSource::Kind::Plugin && samePlugin(_plugins[source.plugin].name, id))) {
                return place;
            }
        }
        return std::nullopt;
    }

    /**
     * A filter's id: `all`, a type's (`weapons`), or a group's (`weapons.energy`).
     */
    std::string ItemIndex::filterId(const std::size_t filter) const
    {
        if (filter >= _filters.size() || !_filters[filter].type) {
            return "all";
        }
        const auto& by = _filters[filter];
        return by.group ? _groups[*by.group].id : std::string(itemTypeId(*by.type));
    }

    /**
     * The place of a filter by its id, as filterId gives it. None for an id the Type list does not have.
     */
    std::optional<std::size_t> ItemIndex::filterById(const std::string_view id) const
    {
        for (std::size_t place = 0; place < _filters.size(); ++place) {
            if (filterId(place) == id) {
                return place;
            }
        }
        return std::nullopt;
    }
}
