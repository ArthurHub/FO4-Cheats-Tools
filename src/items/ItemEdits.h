#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "settings/SettingValues.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::items
{
    using settings::SettingValue;

    /**
     * What an item is to its stats: a gun, a melee weapon, a grenade or mine, or armor and clothing.
     */
    enum class StatKind : std::uint8_t
    {
        Gun = 1,
        Melee = 2,
        Thrown = 4,
        Armor = 8,
    };

    // where an item keeps a stat: in its data, or on the aim model the game makes of a gun as it is equipped
    enum class StatPlace : std::uint8_t
    {
        Data,
        AimModel,
    };

    // the start of the id of a damage a weapon deals beside its own, or of a resistance beside the armor's, before the
    // form ID of its damage type: "type:00060A85"
    inline constexpr std::string_view TYPE_STAT = "type:";

    /**
     * A stat Items » Stats shows and changes: its id, which its texts go by (`stat.<id>`), its section on the page,
     * the kinds of item that have it, whether it is a whole number, and its limits.
     */
    struct StatDef
    {
        std::string_view id;
        std::string_view section;
        std::uint8_t kinds = 0;
        bool whole = false;
        double min = 0.0;
        double max = 0.0;
        StatPlace place = StatPlace::Data;

        [[nodiscard]] bool isOf(const StatKind kind) const
        {
            return (kinds & static_cast<std::uint8_t>(kind)) != 0;
        }
    };

    std::span<const StatDef> statDefs();
    const StatDef* statDef(std::string_view id);

    /**
     * What a text gives a stat: the value, or none for a text that is no such number (`limits` false) or one past the
     * stat's limits (`limits` true).
     */
    struct StatInput
    {
        std::optional<SettingValue> value;
        bool limits = false;
    };

    StatInput readStat(const StatDef& def, std::string_view text);

    /**
     * A stat of an item as the page shows it: its id, its name where the texts have none, as a damage type's; its value
     * now, and the one from before where the mod changed it; and whether it can only be read, as a gun's spread while it
     * is not in hand.
     */
    struct StatRow
    {
        std::string id;
        std::string section;
        std::string name;
        SettingValue value;
        std::optional<SettingValue> start;
        bool readOnly = false;
    };

    /**
     * An item's stats and what else a test needs of it: its ammo, what it fires and its mods by name, empty where it has
     * none, the shots a second it fires, and whether it has data of its own, not its record's, which every copy shares.
     */
    struct ItemSheet
    {
        StatKind kind = StatKind::Gun;
        std::vector<StatRow> stats;
        std::string ammo;
        std::string projectile;
        std::string mods;
        float shotsPerSecond = 0.0f;
        bool ownData = true;
    };

    /**
     * What the mod changed of one item: each changed stat's value and the one from before its first change.
     */
    class ItemEdits
    {
    public:
        struct Edit
        {
            SettingValue original;
            SettingValue value;
        };

        void set(const std::string& stat, const SettingValue& now, const SettingValue& value);
        bool reset(std::string_view stat);
        [[nodiscard]] const Edit* find(std::string_view stat) const;

        [[nodiscard]] const std::map<std::string, Edit, std::less<>>& all() const
        {
            return _edits;
        }

    private:
        std::map<std::string, Edit, std::less<>> _edits;
    };
}
