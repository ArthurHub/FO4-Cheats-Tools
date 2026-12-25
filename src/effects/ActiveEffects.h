#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "search/Search.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

// The effects active on an actor and the kinds of the load order's spells, as Player » Effects and Target » Effects list them.
namespace cheats_tools::effects
{
    /**
     * An effect on an actor now: the number the game gives it there, 0 until it first acts, its magic effect with its name, or
     * its editor ID where it has none, the spell or item it comes from with its name and plugin, and its place among the
     * effects of that one, which tell apart those with no number; its magnitude now, the seconds it has left, none for
     * one that lasts as long as its source does, and whether its conditions or the game hold it off.
     */
    struct ActiveEffect
    {
        std::uint16_t number = 0;
        std::uint32_t formId = 0;
        std::string name;
        std::uint32_t sourceId = 0;
        std::string sourceName;
        std::string sourcePlugin;
        std::uint32_t place = 0;
        float magnitude = 0.0f;
        std::optional<float> secondsLeft;
        bool inactive = false;
        bool hasConditions = false;
    };

    /**
     * What a spell is, by the game's type of it.
     */
    enum class SpellKind : std::uint8_t
    {
        Ability,
        Spell,
        Addiction,
        Disease,
        Other,
    };

    inline constexpr std::size_t SPELL_KIND_COUNT = 5;

    // the kinds' ids, in the order of SpellKind, which their texts and devbench go by
    inline constexpr std::string_view SPELL_KIND_IDS[SPELL_KIND_COUNT]{ "abilities", "spells", "addictions", "diseases", "other" };

    /**
     * How an actor has a spell: not, in its own list, which the game saves with it, or from its base record or its race,
     * which every actor of them shares.
     */
    enum class SpellHold : std::uint8_t
    {
        None,
        Own,
        Record,
    };

    SpellKind spellKindOf(int gameType);
    std::string effectKey(const ActiveEffect& effect);
    std::optional<float> secondsLeft(float duration, float elapsed);
    std::string timeText(float seconds);
    std::string magnitudeText(float magnitude);
    std::vector<std::size_t> findEffects(const std::vector<ActiveEffect>& effects, const search::SearchQuery& query);
    bool sameEffects(const std::vector<ActiveEffect>& a, const std::vector<ActiveEffect>& b);
}
