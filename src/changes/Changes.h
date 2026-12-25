#pragma once

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string_view>
#include <vector>

#include "settings/SettingValues.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::changes
{
    using settings::SettingValue;

    /**
     * What a fact of the game's state is of: the player's level, an actor value, a perk, a spell, a faction they are in, and
     * how one treats them; how many of an item they carry; a quest's status and current stage, a stage done, and an
     * objective; a global; a setting. The list is in this order.
     */
    enum class FactKind : std::uint8_t
    {
        Level,
        ActorValue,
        Perk,
        Spell,
        Faction,
        Relation,
        Item,
        Quest,
        Stage,
        Objective,
        Global,
        Setting,
    };

    /**
     * Which fact: its kind, the form ID of what it is of (a setting's place in the settings' index), and a quest's stage or
     * objective.
     */
    struct FactKey
    {
        FactKind kind = FactKind::Level;
        std::uint32_t form = 0;
        std::uint32_t part = 0;

        auto operator<=>(const FactKey&) const = default;
    };

    /**
     * A fact of the game's state at a time. What is not there has no fact: a perk the player lacks, a stage not done.
     */
    struct Fact
    {
        FactKey key;
        SettingValue value;
    };

    using Facts = std::vector<Fact>;

    /**
     * A fact that differs: what it was and what it is now, none for one that was not there.
     */
    struct Change
    {
        FactKey key;
        std::optional<SettingValue> before;
        std::optional<SettingValue> now;
    };

    /**
     * The sections of the changes, in order; the last has what changes with nothing done.
     */
    enum class ChangeSection : std::uint8_t
    {
        You,
        Items,
        Quests,
        Globals,
        Settings,
        ByItself,
    };

    inline constexpr std::size_t CHANGE_SECTION_COUNT = 6;
    // the sections' ids, as the panel's texts and devbench name them
    inline constexpr std::array<std::string_view, CHANGE_SECTION_COUNT> CHANGE_SECTION_IDS{ "you", "items", "quests", "globals", "settings", "byItself" };

    /**
     * A quest's status and its current stage, as a fact keeps them in one number.
     */
    struct QuestFact
    {
        bool running = false;
        bool shown = false;
        bool completed = false;
        bool failed = false;
        std::uint16_t stage = 0;

        bool operator==(const QuestFact&) const = default;
    };

    std::int32_t packQuest(const QuestFact& quest);
    QuestFact unpackQuest(const SettingValue& value);

    void sortFacts(Facts& facts);
    std::vector<Change> compareFacts(const Facts& before, const Facts& now, bool sameLoad);
    std::set<FactKey> movingFacts(const Facts& first, const Facts& second);
    ChangeSection sectionOf(const FactKey& key, const std::set<FactKey>& moving);
}
