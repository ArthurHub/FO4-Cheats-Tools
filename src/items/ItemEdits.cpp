#include "ItemEdits.h"

#include <algorithm>
#include <array>

namespace
{
    using cheats_tools::items::StatDef;
    using cheats_tools::items::StatKind;
    using cheats_tools::items::StatPlace;

    constexpr auto GUN = static_cast<std::uint8_t>(StatKind::Gun);
    constexpr auto MELEE = static_cast<std::uint8_t>(StatKind::Melee);
    constexpr auto THROWN = static_cast<std::uint8_t>(StatKind::Thrown);
    constexpr auto ARMOR = static_cast<std::uint8_t>(StatKind::Armor);
    constexpr std::uint8_t EVERY = GUN | MELEE | THROWN | ARMOR;

    // what the game keeps in 16 bits
    constexpr double MOST_SHORT = 65535.0;
    // the game divides by a weapon's speed and its reload speed, so neither is ever 0
    constexpr double LEAST_SPEED = 0.01;
    constexpr double MOST_SPEED = 100.0;
    constexpr double MOST_DEGREES = 90.0;
    constexpr double MOST_UNITS = 1'000'000.0;

    // the page's rows, in its order; the damage types' go after the damage and the rating
    constexpr std::array DEFS{
        StatDef{ .id = "damage", .section = "damage", .kinds = GUN | MELEE | THROWN, .whole = true, .max = MOST_SHORT },
        StatDef{ .id = "critDamage", .section = "damage", .kinds = GUN | MELEE, .max = 1000.0 },
        StatDef{ .id = "critCharge", .section = "damage", .kinds = GUN | MELEE, .max = 1000.0 },
        StatDef{ .id = "speed", .section = "attack", .kinds = GUN | MELEE, .min = LEAST_SPEED, .max = MOST_SPEED },
        StatDef{ .id = "reload", .section = "attack", .kinds = GUN, .min = LEAST_SPEED, .max = MOST_SPEED },
        StatDef{ .id = "capacity", .section = "attack", .kinds = GUN, .whole = true, .min = 1.0, .max = MOST_SHORT },
        StatDef{ .id = "projectiles", .section = "attack", .kinds = GUN, .whole = true, .min = 1.0, .max = 100.0 },
        StatDef{ .id = "apCost", .section = "attack", .kinds = GUN | MELEE, .max = 1000.0 },
        StatDef{ .id = "reach", .section = "attack", .kinds = MELEE, .max = 100.0 },
        StatDef{ .id = "spreadLeast", .section = "aim", .kinds = GUN, .max = MOST_DEGREES, .place = StatPlace::AimModel },
        StatDef{ .id = "spreadMost", .section = "aim", .kinds = GUN, .max = MOST_DEGREES, .place = StatPlace::AimModel },
        StatDef{ .id = "recoilLeast", .section = "aim", .kinds = GUN, .max = MOST_DEGREES, .place = StatPlace::AimModel },
        StatDef{ .id = "recoilMost", .section = "aim", .kinds = GUN, .max = MOST_DEGREES, .place = StatPlace::AimModel },
        StatDef{ .id = "rangeLeast", .section = "aim", .kinds = GUN, .max = MOST_UNITS },
        StatDef{ .id = "rangeMost", .section = "aim", .kinds = GUN, .max = MOST_UNITS },
        StatDef{ .id = "outOfRange", .section = "aim", .kinds = GUN, .max = 100.0 },
        StatDef{ .id = "rating", .section = "resistances", .kinds = ARMOR, .whole = true, .max = MOST_SHORT },
        StatDef{ .id = "weight", .section = "item", .kinds = EVERY, .max = 100'000.0 },
        StatDef{ .id = "value", .section = "item", .kinds = EVERY, .whole = true, .max = cheats_tools::settings::MOST_WHOLE },
    };

    // a damage or a resistance of a type; its section is the kind of item's
    constexpr StatDef TYPED{ .id = cheats_tools::items::TYPE_STAT, .section = "damage", .kinds = EVERY, .whole = true, .max = 1'000'000.0 };
}

namespace cheats_tools::items
{
    /**
     * Every stat of the page but the damage types', in the page's order.
     */
    std::span<const StatDef> statDefs()
    {
        return DEFS;
    }

    /**
     * The stat of an id, a damage type's by its id's start; null for none.
     */
    const StatDef* statDef(const std::string_view id)
    {
        if (id.starts_with(TYPE_STAT)) {
            return &TYPED;
        }
        const auto found = std::ranges::find(DEFS, id, &StatDef::id);
        return found == DEFS.end() ? nullptr : &*found;
    }

    /**
     * Reads the value a text gives a stat, a whole number for one that is.
     */
    StatInput readStat(const StatDef& def, const std::string_view text)
    {
        const auto value = settings::parseValue(def.whole ? SettingValue(std::int32_t{ 0 }) : SettingValue(0.0f), text);
        if (!value) {
            return {};
        }
        const double number = def.whole ? std::get<std::int32_t>(*value) : static_cast<double>(std::get<float>(*value));
        // a limit's own float may be a hair past it
        const double slack = def.whole ? 0.0 : 1.0e-6;
        return number < def.min - slack || number > def.max + slack ? StatInput{ .limits = true } : StatInput{ .value = value };
    }

    /**
     * Changes a stat from its value now. The value from before its first change stays kept, and a stat given that one again
     * is no longer changed.
     */
    void ItemEdits::set(const std::string& stat, const SettingValue& now, const SettingValue& value)
    {
        const auto edit = _edits.try_emplace(stat, now, value).first;
        edit->second.value = value;
        if (settings::sameValue(edit->second.original, value)) {
            _edits.erase(edit);
        }
    }

    /**
     * Forgets a stat's change; false for one not changed.
     */
    bool ItemEdits::reset(const std::string_view stat)
    {
        const auto edit = _edits.find(stat);
        if (edit == _edits.end()) {
            return false;
        }
        _edits.erase(edit);
        return true;
    }

    const ItemEdits::Edit* ItemEdits::find(const std::string_view stat) const
    {
        const auto edit = _edits.find(stat);
        return edit == _edits.end() ? nullptr : &edit->second;
    }
}
