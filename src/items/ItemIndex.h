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

namespace cheats_tools::items
{
    /**
     * The kind of an item, as the browser's Type list has them. Books holds the game's books and holotapes.
     */
    enum class ItemType : std::uint8_t
    {
        Weapon,
        Armor,
        Ammo,
        Aid,
        Book,
        Misc,
        Key,
    };

    inline constexpr std::array ITEM_TYPES{ ItemType::Weapon, ItemType::Armor, ItemType::Ammo, ItemType::Aid, ItemType::Book, ItemType::Misc, ItemType::Key };

    // a type's id, which the panel's texts (`items.type.<id>`) and devbench find it by, in the order of ITEM_TYPES
    inline constexpr std::array<std::string_view, ITEM_TYPES.size()> ITEM_TYPE_IDS{ "weapons", "armor", "ammo", "aid", "books", "misc", "keys" };

    inline constexpr std::string_view itemTypeId(const ItemType type)
    {
        return ITEM_TYPE_IDS[static_cast<std::size_t>(type)];
    }

    // an armor's biped slots, 30 to 61, as the bits of ItemEntry::slots, bit 0 the first
    inline constexpr std::size_t BIPED_SLOTS = 32;
    inline constexpr int FIRST_BIPED_SLOT = 30;

    /**
     * A plugin of the load order: its file name, whether it is a light plugin, and its index in the load order, the
     * high byte of its forms' IDs, or the light plugin's own index for one.
     */
    struct ItemPlugin
    {
        std::string name;
        bool light = false;
        std::uint16_t index = 0;
    };

    /**
     * A group of items under a type, as weapons' Energy, by its id (`weapons.energy`), which the panel's texts
     * (`items.group.<id>`) and devbench find it by.
     */
    struct ItemGroupDef
    {
        std::string id;
        ItemType type = ItemType::Misc;
    };

    /**
     * An item as the game's scan gives it: its form ID in this game, its plugin (by its place in the index's plugins),
     * its type, the groups it is in (a bit for each place in the index's groups), its name in UTF-8, whether it is a
     * mod's data record or a quest item, which the index leaves out while it hides those, and what splits its group
     * into subgroups (ItemParts): an armor's biped slots (bit 0 is slot 30), a weapon's traits (weapon_traits); and
     * whether no leveled list gives it, no container or NPC holds it and no recipe makes it, which leaves a weapon or an armor out while the index
     * lists only the obtainable ones.
     */
    struct ItemEntry
    {
        std::uint32_t formId = 0;
        std::size_t plugin = 0;
        ItemType type = ItemType::Misc;
        std::uint64_t groups = 0;
        std::string name;
        bool data = false;
        std::uint32_t slots = 0;
        std::uint32_t traits = 0;
        bool unobtainable = false;
    };

    std::string_view withoutTag(std::string_view name);

    /**
     * Where the browser's rows come from, its From list: every plugin, or one plugin.
     */
    struct ItemSource
    {
        enum class Kind : std::uint8_t
        {
            AllPlugins,
            Plugin,
        };

        Kind kind = Kind::AllPlugins;
        // the plugin's place in the index's plugins, for a plugin
        std::size_t plugin = 0;
    };

    /**
     * An entry of the browser's Type list: every type, a type, or a group of a type.
     */
    struct ItemFilter
    {
        std::optional<ItemType> type;
        // the group's place in the index's groups
        std::optional<std::size_t> group;
    };

    /**
     * Every item of the load order, built once from the game's scan, and what the item browser asks of it: the sources
     * and the Type list, how many items each pair has, and the items of a source and a filter that match a query. Items
     * are kept sorted by name without a sorting tag, so each of these is in name order, and the items of one name are
     * together. Places in it are stable for its life.
     */
    class ItemIndex
    {
    public:
        static constexpr std::size_t MAX_GROUPS = 64;

        /**
         * What the index lists, from the config: one item of each name in a list, the data items or none, names with
         * their sorting tags or without, which the search matches as shown, every weapon and armor or only those the
         * player can get in normal play, and the From list's plugins in load order or by name.
         */
        struct Options
        {
            bool collapseSameNames = false;
            bool hideData = false;
            bool hideTags = false;
            bool obtainableOnly = false;
            bool pluginsByName = false;

            bool operator==(const Options&) const = default;
        };

        // an empty index, of a game whose items have not been read
        ItemIndex() = default;
        ItemIndex(std::vector<ItemPlugin> plugins, std::vector<ItemGroupDef> groups, std::vector<ItemEntry> entries);

        [[nodiscard]] const std::vector<ItemPlugin>& plugins() const
        {
            return _plugins;
        }

        [[nodiscard]] const std::vector<ItemGroupDef>& groups() const
        {
            return _groups;
        }

        [[nodiscard]] const std::vector<ItemEntry>& entries() const
        {
            return _entries;
        }

        [[nodiscard]] const std::vector<ItemSource>& sources() const
        {
            return _sources;
        }

        [[nodiscard]] const std::vector<ItemFilter>& filters() const
        {
            return _filters;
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
        [[nodiscard]] std::string_view name(std::size_t place) const;
        [[nodiscard]] std::uint32_t localId(const ItemEntry& entry) const;
        [[nodiscard]] bool isIn(const ItemEntry& entry, std::size_t source, std::size_t filter) const;
        [[nodiscard]] std::size_t count(std::size_t source, std::size_t filter) const;
        [[nodiscard]] std::vector<std::size_t> find(std::size_t source, std::size_t filter, const search::SearchQuery& query, std::optional<std::size_t> slot = std::nullopt) const;
        [[nodiscard]] std::array<std::size_t, BIPED_SLOTS> slotCounts(std::size_t source, std::size_t filter) const;
        [[nodiscard]] std::vector<std::size_t> everyItem(std::size_t filter) const;
        [[nodiscard]] std::size_t sameNameCount(std::size_t place, std::size_t source, std::size_t filter) const;
        [[nodiscard]] std::optional<std::size_t> findForm(std::string_view plugin, std::uint32_t localId) const;
        [[nodiscard]] std::optional<std::size_t> sourceById(std::string_view id) const;
        [[nodiscard]] std::vector<std::size_t> sourcesInOrder() const;
        [[nodiscard]] std::optional<std::size_t> filterById(std::string_view id) const;
        [[nodiscard]] std::string filterId(std::size_t filter) const;

    private:
        void countItems();
        [[nodiscard]] bool hidden(const ItemEntry& entry) const;

        std::vector<ItemPlugin> _plugins;
        std::vector<ItemGroupDef> _groups;
        std::vector<ItemEntry> _entries;
        // each item's name as the search folds it, with its sorting tags and without, and the name without them as an
        // offset and a length in bytes within the name
        std::vector<search::FoldedName> _names;
        std::vector<search::FoldedName> _bareNames;
        std::vector<std::pair<std::size_t, std::size_t>> _bareRanges;
        // each item's name without its sorting tag, by a number that items of the same name share
        std::vector<std::uint32_t> _nameIds;
        std::vector<ItemSource> _sources;
        std::vector<ItemFilter> _filters;
        // each item's place in the Type list for its type, and for each of its groups' bits
        std::array<std::size_t, ITEM_TYPES.size()> _typeFilter{};
        std::vector<std::size_t> _groupFilter;
        std::vector<std::size_t> _pluginSource;
        // how many items each source has of each filter, a row of filters per source, as the options list them
        std::vector<std::size_t> _counts;
        Options _options;
        std::uint32_t _revision = 0;
    };
}
