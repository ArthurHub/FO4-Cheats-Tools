#include "QuestIndex.h"

#include <algorithm>
#include <cctype>
#include <numeric>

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

namespace cheats_tools::world
{
    /**
     * A quest's section: Completed for a completed or a failed quest, running or not; else Running while it shows an
     * objective, Running, not shown while it shows none, or Not running.
     */
    QuestStatus QuestState::status() const
    {
        if (completed || failed) {
            return QuestStatus::Completed;
        }
        if (!running) {
            return QuestStatus::NotRunning;
        }
        return shown ? QuestStatus::Running : QuestStatus::RunningNotShown;
    }

    /**
     * Builds the index: the records sorted by their shown name as the search folds it (case and accents ignored), then
     * in load order and by form ID; the sources, All plugins then each plugin with quests in load order; and the type
     * values the records carry.
     */
    QuestIndex::QuestIndex(std::vector<std::string> plugins, std::vector<QuestEntry> entries)
        : _plugins(std::move(plugins))
    {
        std::vector<std::string> shown;
        std::vector<search::FoldedName> names;
        shown.reserve(entries.size());
        names.reserve(entries.size());
        for (const auto& entry : entries) {
            shown.push_back(questShownName(entry.name, entry.editorId));
            names.emplace_back(shown.back());
        }
        std::vector<std::size_t> order(entries.size());
        std::iota(order.begin(), order.end(), std::size_t{ 0 });
        std::ranges::stable_sort(order, [&](const std::size_t a, const std::size_t b) {
            if (names[a] != names[b]) {
                return names[a] < names[b];
            }
            if (entries[a].plugin != entries[b].plugin) {
                return entries[a].plugin < entries[b].plugin;
            }
            return entries[a].localId < entries[b].localId;
        });
        _entries.reserve(entries.size());
        _shownNames.reserve(entries.size());
        _names.reserve(entries.size());
        _editorIds.reserve(entries.size());
        _editorWords.reserve(entries.size());
        for (const auto place : order) {
            _editorIds.emplace_back(entries[place].editorId);
            _editorWords.emplace_back(search::identifierWords(entries[place].editorId));
            _entries.push_back(std::move(entries[place]));
            _shownNames.push_back(std::move(shown[place]));
            _names.push_back(std::move(names[place]));
        }

        _sources.push_back({ .allPlugins = true });
        std::vector<bool> hasQuests(_plugins.size(), false);
        for (const auto& entry : _entries) {
            if (entry.plugin < hasQuests.size()) {
                hasQuests[entry.plugin] = true;
            }
            if (std::ranges::find(_types, entry.type) == _types.end()) {
                _types.push_back(entry.type);
            }
        }
        std::ranges::sort(_types);
        for (std::size_t plugin = 0; plugin < _plugins.size(); ++plugin) {
            if (hasQuests[plugin]) {
                _sources.push_back({ .allPlugins = false, .plugin = plugin });
            }
        }
    }

    /**
     * Sets what the index lists, counting a change so the lists taken from it are taken again.
     */
    void QuestIndex::setOptions(const Options& options)
    {
        if (options != _options) {
            _options = options;
            ++_revision;
        }
    }

    /**
     * The name a quest is listed and found by (questShownName).
     */
    const std::string& QuestIndex::shownName(const std::size_t place) const
    {
        static const std::string none;
        return place < _shownNames.size() ? _shownNames[place] : none;
    }

    /**
     * Whether a record is listed in a source (every plugin, or its own) and of a type, any type with none: one of type
     * None only while the options list every type, a control quest only while they list control quests.
     */
    bool QuestIndex::isIn(const std::size_t place, const std::size_t source, const std::optional<int> type) const
    {
        if (source >= _sources.size() || place >= _entries.size()) {
            return false;
        }
        const auto& entry = _entries[place];
        if (_options.pipBoyOnly && entry.type == 0) {
            return false;
        }
        if (_options.hideControl && isControlQuestName(entry.name)) {
            return false;
        }
        if (type && entry.type != *type) {
            return false;
        }
        const auto& from = _sources[source];
        return from.allPlugins || entry.plugin == from.plugin;
    }

    /**
     * How many quests a source lists of a type (any type with none), as find lists them with no query.
     */
    std::size_t QuestIndex::count(const std::size_t source, const std::optional<int> type) const
    {
        std::size_t total = 0;
        for (std::size_t place = 0; place < _entries.size(); ++place) {
            total += isIn(place, source, type) ? 1 : 0;
        }
        return total;
    }

    /**
     * The places of a source's quests of a type (any type with none) that the query finds, every one with an empty
     * query, in the index's order: its words starting words of the shown name, the editor ID or the editor ID's words
     * ("molecular", "MQ102", "MQ 102"), or the whole query a form ID (search::formIdQuery) that is the quest's form ID or its form ID within
     * its plugin.
     */
    std::vector<std::size_t> QuestIndex::find(const std::size_t source, const std::optional<int> type, const search::SearchQuery& query) const
    {
        std::vector<std::size_t> found;
        const auto formId = query.empty() ? std::nullopt : search::formIdQuery(query.text());
        for (std::size_t place = 0; place < _entries.size(); ++place) {
            if (!isIn(place, source, type)) {
                continue;
            }
            const auto& entry = _entries[place];
            if (query.empty() || search::matches(query, _names[place]) || search::matches(query, _editorIds[place]) || search::matches(query, _editorWords[place]) ||
                (formId && (*formId == entry.formId || *formId == entry.localId))) {
                found.push_back(place);
            }
        }
        return found;
    }

    /**
     * A record by its form ID in this game.
     */
    std::optional<std::size_t> QuestIndex::byForm(const std::uint32_t formId) const
    {
        const auto found = std::ranges::find(_entries, formId, &QuestEntry::formId);
        if (found == _entries.end()) {
            return std::nullopt;
        }
        return static_cast<std::size_t>(found - _entries.begin());
    }

    /**
     * A record by its plugin's file name, case ignored, and its form ID within the plugin.
     */
    std::optional<std::size_t> QuestIndex::findForm(const std::string_view plugin, const std::uint32_t localId) const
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
     * A source by its id: all, or a plugin's file name, case ignored.
     */
    std::optional<std::size_t> QuestIndex::sourceById(const std::string_view id) const
    {
        for (std::size_t source = 0; source < _sources.size(); ++source) {
            if (samePlugin(sourceId(source), id)) {
                return source;
            }
        }
        return std::nullopt;
    }

    std::string QuestIndex::sourceId(const std::size_t source) const
    {
        if (source >= _sources.size()) {
            return {};
        }
        const auto& from = _sources[source];
        return from.allPlugins ? std::string(ALL_QUEST_SOURCE) : _plugins[from.plugin];
    }

    /**
     * Whether a quest's name is a control quest's: in brackets, spaces before it aside, as the game names the quests
     * that run others' scenes, fights and dialogue ("[BoS100 Fight Controller]", "[Manages the main questline for
     * C2]"), which the Pip-Boy never shows.
     */
    bool isControlQuestName(const std::string_view name)
    {
        const auto first = name.find_first_not_of(' ');
        return first != std::string_view::npos && name[first] == '[';
    }

    /**
     * The name a quest is listed by where the game does not fill it: each of its tokens ("<Alias=ActualLocation>", which
     * the game fills only for a running quest) as "…", a leading "…:" dropped ("<Alias=ActualLocation>: Greenskins" is
     * "Greenskins", "Defend <Alias=ActualLocation>" is "Defend …"); the editor ID where that leaves nothing else.
     */
    std::string questShownName(const std::string_view name, const std::string_view editorId)
    {
        constexpr std::string_view ELLIPSIS = "\xE2\x80\xA6"; // \u2026
        std::string shown;
        // the name less its tokens and separators: what it says apart from them
        std::string words;
        std::size_t at = 0;
        while (at < name.size()) {
            const auto open = name.find('<', at);
            const auto close = open == std::string_view::npos ? std::string_view::npos : name.find('>', open);
            const auto text = name.substr(at, close == std::string_view::npos ? std::string_view::npos : open - at);
            shown += text;
            words += text;
            if (close == std::string_view::npos) {
                break;
            }
            shown += ELLIPSIS;
            at = close + 1;
        }
        if (words.find_first_not_of(" :") == std::string::npos) {
            return std::string(editorId.empty() ? name : editorId);
        }
        if (shown.starts_with(ELLIPSIS) && shown.compare(ELLIPSIS.size(), 1, ":") == 0) {
            shown.erase(0, shown.find_first_not_of(": ", ELLIPSIS.size()));
        }
        return shown;
    }

    /**
     * A type value's id, its strings' key, empty for a value the game does not name, which shows as its number.
     */
    std::string_view questTypeId(const int type)
    {
        if (type < 0 || static_cast<std::size_t>(type) >= QUEST_TYPE_IDS.size()) {
            return {};
        }
        return QUEST_TYPE_IDS[static_cast<std::size_t>(type)];
    }
}
