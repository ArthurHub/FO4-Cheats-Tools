#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "search/Search.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::world
{
    // the From list's id of its first source; a plugin's is its file name
    inline constexpr std::string_view ALL_QUEST_SOURCE = "all";

    // each value of a quest's type (QUEST_DATA::questType) the game names, in its order: the ids of its strings' keys;
    // a value past them has no id and shows as its number
    inline constexpr std::array<std::string_view, 11>
        QUEST_TYPE_IDS{ "none", "main", "brotherhood", "institute", "minutemen", "railroad", "misc", "side", "dlc01", "dlc02", "dlc03" };

    /**
     * A quest's status, a section of World » Quests in the design's order: a running quest is Running while it shows an
     * objective, as the Pip-Boy lists it, else Running, not shown (dialogue, a side job not yet offered, a manager); a
     * completed or failed quest is Completed whether it still runs or not.
     */
    enum class QuestStatus : std::uint8_t
    {
        Running,
        RunningNotShown,
        Completed,
        NotRunning,
    };

    inline constexpr std::size_t QUEST_STATUS_COUNT = 4;
    // each status's id, in the order of QuestStatus: its section's id and the id of its strings' key
    inline constexpr std::array<std::string_view, QUEST_STATUS_COUNT> QUEST_STATUS_IDS{ "running", "runningNotShown", "completed", "notRunning" };

    /**
     * A quest record as the game's scan gives it: its form ID in this game, its plugin (by its place in the index's
     * plugins, in load order) and its form ID within it, its editor ID and name in UTF-8 (either empty where it has
     * none), its type value, and whether the story manager starts it on an event.
     */
    struct QuestEntry
    {
        std::uint32_t formId = 0;
        std::size_t plugin = 0;
        std::uint32_t localId = 0;
        std::string editorId;
        std::string name;
        int type = 0;
        bool event = false;
    };

    /**
     * A quest's state as the game has it now: running, whether it shows an objective (one displayed, completed or
     * failed, as the Pip-Boy lists it), completed and failed (its flags), its current stage, whether
     * it runs once and has run, which no start runs again, and its name as the Pip-Boy shows it, its tokens filled in
     * (empty where its name has no token, the quest does not run, or the game leaves a token unfilled).
     */
    struct QuestState
    {
        bool running = false;
        bool shown = false;
        bool completed = false;
        bool failed = false;
        std::uint16_t stage = 0;
        bool ranOnce = false;
        std::string name;

        [[nodiscard]] QuestStatus status() const;
    };

    /**
     * A stage of a quest as the game has it now: its index and whether it is done.
     */
    struct QuestStage
    {
        std::uint16_t index = 0;
        bool done = false;
    };

    /**
     * The state of an objective as the quest's page lists it: shown, completed or failed and still listed, or hidden:
     * one the quest has not shown yet (dormant).
     */
    enum class ObjectiveState : std::uint8_t
    {
        Shown,
        Completed,
        Failed,
        Hidden,
    };

    /**
     * An objective the quest's page lists: its index, its state and its text with its aliases filled in.
     */
    struct QuestObjective
    {
        std::uint32_t index = 0;
        ObjectiveState state = ObjectiveState::Shown;
        std::string text;
    };

    /**
     * What a quest's alias is a slot for: one reference, a collection of references, or a location.
     */
    enum class AliasKind : std::uint8_t
    {
        Reference,
        Collection,
        Location,
    };

    /**
     * What an alias holds: a reference or a location, its name (empty where it has none), its form ID in this game,
     * and the plugin that defines it, empty for one the game made at run time.
     */
    struct AliasHolder
    {
        std::string name;
        std::uint32_t formId = 0;
        std::string plugin;
    };

    /**
     * A quest's alias as its page lists it: its ID, its name, its kind and what it holds now, none while it is empty.
     */
    struct QuestAlias
    {
        std::uint32_t id = 0;
        std::string name;
        AliasKind kind = AliasKind::Reference;
        std::vector<AliasHolder> holds;
    };

    /**
     * A quest as its page reads it each frame: its state, its stages by index, its objectives (those it shows in its
     * order, then those it has not shown yet in its order) and its aliases in its order.
     */
    struct QuestProgress
    {
        QuestState state;
        std::vector<QuestStage> stages;
        std::vector<QuestObjective> objectives;
        std::vector<QuestAlias> aliases;
    };

    /**
     * A stage's log entry, read once as the quest's page is shown: the stage's index and its first log entry's text.
     */
    struct StageLog
    {
        std::uint16_t index = 0;
        std::string text;
    };

    /**
     * Where World » Quests' rows come from, its From list: every plugin, or one plugin.
     */
    struct QuestSource
    {
        bool allPlugins = true;
        // the plugin's place in the index's plugins, for a plugin
        std::size_t plugin = 0;
    };

    /**
     * Every quest record of the load order, built once from the game's scan, and what World » Quests asks of it: the
     * sources and the type values with their counts, and the quests of a source and a type that a query finds, by name,
     * by editor ID or by form ID. Records are kept in the order they are shown, by the name they are shown with
     * (questShownName: the name with its tokens as "…", else the editor ID), then in load order. While the options list the Pip-Boy's quests only, a quest of type
     * None (0), which no Pip-Boy group shows (dialogue, scenes, radiant and system quests), is left out; while they
     * hide control quests, so is a quest named in brackets, as the game names the quests that run others ("[BoS100
     * Fight Controller]"). Places in it are stable for its life; a quest's status is the game's, read apart.
     */
    class QuestIndex
    {
    public:
        /**
         * What the index lists, the page's session switches: the Pip-Boy's quests only, or every type; control quests
         * hidden, or listed.
         */
        struct Options
        {
            bool pipBoyOnly = true;
            bool hideControl = true;

            bool operator==(const Options&) const = default;
        };

        // an empty index, of a game whose quests have not been read
        QuestIndex() = default;
        QuestIndex(std::vector<std::string> plugins, std::vector<QuestEntry> entries);

        [[nodiscard]] const std::vector<std::string>& plugins() const
        {
            return _plugins;
        }

        [[nodiscard]] const std::vector<QuestEntry>& entries() const
        {
            return _entries;
        }

        [[nodiscard]] const std::vector<QuestSource>& sources() const
        {
            return _sources;
        }

        // the type values the records carry, in order
        [[nodiscard]] const std::vector<int>& types() const
        {
            return _types;
        }

        [[nodiscard]] const Options& options() const
        {
            return _options;
        }

        // counts the changes of the options, so a list taken from the index knows to take it again
        [[nodiscard]] std::uint32_t revision() const
        {
            return _revision;
        }

        void setOptions(const Options& options);
        [[nodiscard]] const std::string& shownName(std::size_t place) const;
        [[nodiscard]] std::size_t count(std::size_t source, std::optional<int> type) const;
        [[nodiscard]] std::vector<std::size_t> find(std::size_t source, std::optional<int> type, const search::SearchQuery& query) const;
        [[nodiscard]] std::optional<std::size_t> byForm(std::uint32_t formId) const;
        [[nodiscard]] std::optional<std::size_t> findForm(std::string_view plugin, std::uint32_t localId) const;
        [[nodiscard]] std::optional<std::size_t> sourceById(std::string_view id) const;
        [[nodiscard]] std::string sourceId(std::size_t source) const;

    private:
        [[nodiscard]] bool isIn(std::size_t place, std::size_t source, std::optional<int> type) const;

        std::vector<std::string> _plugins;
        std::vector<QuestEntry> _entries;
        // each record's shown name (questShownName), and as the search folds it, and its editor ID folded whole and as words
        std::vector<std::string> _shownNames;
        std::vector<search::FoldedName> _names;
        std::vector<search::FoldedName> _editorIds;
        std::vector<search::FoldedName> _editorWords;
        std::vector<QuestSource> _sources;
        std::vector<int> _types;
        Options _options;
        std::uint32_t _revision = 0;
    };

    std::string_view questTypeId(int type);
    std::string questShownName(std::string_view name, std::string_view editorId);
    bool isControlQuestName(std::string_view name);
}
