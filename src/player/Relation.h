#pragma once

#include <array>
#include <cstddef>
#include <optional>

namespace cheats_tools::player
{
    /**
     * How a faction treats the player, in the order Player » Reputation's stepper shows them.
     */
    enum class Relation
    {
        Enemy,
        Neutral,
        Ally,
        Friend
    };

    inline constexpr std::size_t RELATION_COUNT = 4;

    // each relation's id, its text's key part ("reputation.relation.enemy") and its devbench name
    inline constexpr std::array<const char*, RELATION_COUNT> RELATION_IDS{ "enemy", "neutral", "ally", "friend" };

    // the engine's fight reaction numbers (FIGHT_REACTION): neutral 0, enemy 1, ally 2, friend 3
    inline constexpr int FIGHT_NEUTRAL = 0;
    inline constexpr int FIGHT_ENEMY = 1;
    inline constexpr int FIGHT_ALLY = 2;
    inline constexpr int FIGHT_FRIEND = 3;

    /**
     * The engine's fight reaction a relation sets, both ways, as Papyrus Faction.SetEnemy and SetAlly set it.
     */
    [[nodiscard]] constexpr int fightReactionOf(const Relation relation)
    {
        switch (relation) {
        case Relation::Enemy:
            return FIGHT_ENEMY;
        case Relation::Ally:
            return FIGHT_ALLY;
        case Relation::Friend:
            return FIGHT_FRIEND;
        case Relation::Neutral:
        default:
            return FIGHT_NEUTRAL;
        }
    }

    /**
     * A faction's relation to the player from its fight reaction toward the player's faction, Enemy wherever it holds
     * the player an enemy or expelled, as Cheat Terminal reads it. A reaction the engine does not name reads Neutral.
     */
    [[nodiscard]] constexpr Relation relationOf(const int fightReaction, const bool enemyOrExpelled)
    {
        if (enemyOrExpelled) {
            return Relation::Enemy;
        }
        switch (fightReaction) {
        case FIGHT_ENEMY:
            return Relation::Enemy;
        case FIGHT_ALLY:
            return Relation::Ally;
        case FIGHT_FRIEND:
            return Relation::Friend;
        default:
            return Relation::Neutral;
        }
    }

    /**
     * The relation of a stepper's place or an action's `relation` value, none out of range.
     */
    [[nodiscard]] constexpr std::optional<Relation> relationAt(const int place)
    {
        if (place < 0 || place >= static_cast<int>(RELATION_COUNT)) {
            return std::nullopt;
        }
        return static_cast<Relation>(place);
    }
}
