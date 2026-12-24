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

namespace cheats_tools::lists
{
    /**
     * What a leveled list gives: items (LVLI) or NPCs (LVLN).
     */
    enum class ListKind : std::uint8_t
    {
        Items,
        Npcs
    };

    inline constexpr std::array<std::string_view, 2> LIST_KIND_IDS{ "items", "npcs" };

    /**
     * A leveled list of the load order: its form ID in this game, its plugin by its place in the index's plugins, its form
     * ID within it, and its editor ID, or its form ID where the game has none for it.
     */
    struct LeveledList
    {
        std::uint32_t formId = 0;
        std::size_t plugin = 0;
        std::uint32_t localId = 0;
        std::string editorId;
        ListKind kind = ListKind::Items;
    };

    /**
     * Every leveled list of the load order, by editor ID, and what the page asks of it: the plugins with lists, how many a
     * plugin has of a kind, and those a query finds. Places in it are stable for its life.
     */
    class LeveledIndex
    {
    public:
        LeveledIndex(std::vector<std::string> plugins, std::vector<LeveledList> lists);

        [[nodiscard]] const std::vector<std::string>& plugins() const
        {
            return _plugins;
        }

        [[nodiscard]] const std::vector<LeveledList>& lists() const
        {
            return _lists;
        }

        // the plugins that have lists, by place, in load order
        [[nodiscard]] const std::vector<std::size_t>& sources() const
        {
            return _sources;
        }

        [[nodiscard]] std::vector<std::size_t> find(std::optional<std::size_t> plugin, std::optional<ListKind> kind, const search::SearchQuery& query) const;
        [[nodiscard]] std::size_t count(std::optional<std::size_t> plugin, std::optional<ListKind> kind) const;
        [[nodiscard]] std::optional<std::size_t> byForm(std::uint32_t formId) const;

    private:
        [[nodiscard]] bool isIn(const LeveledList& list, std::optional<std::size_t> plugin, std::optional<ListKind> kind) const;

        std::vector<std::string> _plugins;
        std::vector<LeveledList> _lists;
        std::vector<search::FoldedName> _words;
        std::vector<std::size_t> _sources;
    };

    /**
     * An entry of a leveled list as the game has it: what it gives (its name, else its editor ID, else its form ID), from
     * which level, how many, the chance of nothing in percent, whether a script added it, and whether it is a list itself.
     */
    struct LeveledEntry
    {
        std::uint32_t formId = 0;
        std::string name;
        int level = 0;
        int count = 0;
        int chanceNone = 0;
        bool byScript = false;
        bool isList = false;
    };

    /**
     * A leveled list as the game has it now: its own chance of nothing in percent, by a global where one gives it, its
     * flags as the editor names them, and its entries.
     */
    struct LeveledFacts
    {
        std::uint32_t formId = 0;
        std::string editorId;
        std::string plugin;
        std::uint32_t localId = 0;
        ListKind kind = ListKind::Items;
        int chanceNone = 0;
        std::string chanceGlobal;
        bool allLevels = false;
        bool eachInCount = false;
        bool useAll = false;
        std::vector<LeveledEntry> entries;
    };

    /**
     * What a roll gave: a thing by name, and how many of it.
     */
    struct Given
    {
        std::string name;
        std::uint32_t count = 0;
    };

    std::vector<LeveledEntry> byLevel(std::vector<LeveledEntry> entries);
    std::string givenText(const std::vector<Given>& given, std::size_t limit, const std::string& more);
}
