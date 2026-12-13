#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Spawning.h"
#include "search/Search.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::actors
{
    // the From list's ids of its first two sources; a plugin's is its file name
    inline constexpr std::string_view COMMON_SOURCE = "common";
    inline constexpr std::string_view ALL_SOURCE = "all";

    /**
     * An NPC record as the game's scan gives it: its form ID in this game, its plugin (by its place in the index's
     * plugins, which are in load order) and its form ID within it, its name in UTF-8, its kind, and whether it is
     * Unique (spawned as a copy), leveled (the game picks the variant) or flagged a face preset; and its race's form
     * ID, through its template where the template gives its traits.
     */
    struct NpcEntry
    {
        std::uint32_t formId = 0;
        std::size_t plugin = 0;
        std::uint32_t localId = 0;
        std::string name;
        NpcType type = NpcType::Other;
        bool unique = false;
        bool leveled = false;
        bool preset = false;
        std::uint32_t race = 0;
    };

    /**
     * A group of Common NPCs as the file names them: its name, and its NPCs by plugin and local form ID.
     */
    struct CommonNpcRef
    {
        std::string plugin;
        std::uint32_t localId = 0;
    };

    struct CommonGroupDef
    {
        std::string name;
        std::vector<CommonNpcRef> npcs;
    };

    /**
     * A group of Common NPCs as the index lists it: its name, and the places of its NPCs that the load order has, in
     * the file's order.
     */
    struct CommonGroup
    {
        std::string name;
        std::vector<std::size_t> npcs;
    };

    /**
     * Where the Spawn page's rows come from, its From list: the Common NPCs, every plugin, or one plugin.
     */
    struct NpcSource
    {
        enum class Kind : std::uint8_t
        {
            Common,
            AllPlugins,
            Plugin,
        };

        Kind kind = Kind::AllPlugins;
        // the plugin's place in the index's plugins, for a plugin
        std::size_t plugin = 0;
    };

    /**
     * Every NPC record of the load order, built once from the game's scan, and what the Spawn page asks of it: the
     * sources, how many NPCs a source has of a type, and the NPCs of a source and a type that match a query. Records
     * are kept in name order, those of one name together: the leveled first, then in load order, so the first of a name
     * is the one the page lists while it lists one of each name. The Common NPCs are the file's groups, in its order,
     * each listing every NPC it names. Places in it are stable for its life.
     */
    class NpcIndex
    {
    public:
        /**
         * What the index lists, from the config: one NPC of each name in a source and a type, or every record.
         */
        struct Options
        {
            bool oneOfEachName = true;

            bool operator==(const Options&) const = default;
        };

        // an empty index, of a game whose NPCs have not been read
        NpcIndex() = default;
        NpcIndex(std::vector<std::string> plugins, std::vector<NpcEntry> entries, const std::vector<CommonGroupDef>& groups);

        [[nodiscard]] const std::vector<std::string>& plugins() const
        {
            return _plugins;
        }

        [[nodiscard]] const std::vector<NpcEntry>& entries() const
        {
            return _entries;
        }

        [[nodiscard]] const std::vector<CommonGroup>& commonGroups() const
        {
            return _groups;
        }

        // how many NPCs the Common NPCs file names that the load order does not have
        [[nodiscard]] std::size_t commonMissing() const
        {
            return _commonMissing;
        }

        [[nodiscard]] const std::vector<NpcSource>& sources() const
        {
            return _sources;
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
        void setCommonGroups(const std::vector<CommonGroupDef>& groups);
        [[nodiscard]] std::size_t count(std::size_t source, std::optional<NpcType> type) const;
        [[nodiscard]] std::vector<std::size_t> find(std::size_t source, std::optional<NpcType> type, const search::SearchQuery& query, bool everyRecord = false) const;
        [[nodiscard]] std::vector<std::vector<std::size_t>> findCommon(std::optional<NpcType> type, const search::SearchQuery& query) const;
        [[nodiscard]] std::size_t sameNameCount(std::size_t place) const;
        [[nodiscard]] bool isFirstOfName(std::size_t place) const;
        [[nodiscard]] std::optional<std::size_t> findForm(std::string_view plugin, std::uint32_t localId) const;
        [[nodiscard]] std::optional<std::size_t> sourceById(std::string_view id) const;
        [[nodiscard]] std::string sourceId(std::size_t source) const;

    private:
        [[nodiscard]] bool isIn(std::size_t place, std::size_t source, std::optional<NpcType> type) const;
        [[nodiscard]] bool foundBy(std::size_t place, const search::SearchQuery& query, std::optional<std::uint32_t> formId) const;

        std::vector<std::string> _plugins;
        std::vector<NpcEntry> _entries;
        // each record's name as the search folds it, and a number that records of the same name share
        std::vector<search::FoldedName> _names;
        std::vector<std::uint32_t> _nameIds;
        std::vector<CommonGroup> _groups;
        std::size_t _commonMissing = 0;
        std::vector<NpcSource> _sources;
        Options _options;
        std::uint32_t _revision = 0;
    };

    std::optional<NpcType> npcTypeById(std::string_view id);
}
