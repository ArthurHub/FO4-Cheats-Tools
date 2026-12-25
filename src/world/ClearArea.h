#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::world
{
    // how far from the player Clear the area reaches, in meters, as far as Target » Nearby lists
    inline constexpr int CLEAR_AREA_METERS = 50;
    // the most names its question tells of a list
    inline constexpr std::size_t MAX_TOLD_NAMES = 6;

    /**
     * What Clear the area does to the actors near the player.
     */
    enum class ClearArea : std::uint8_t
    {
        Kill,
        Pacify,
        Resurrect
    };

    inline constexpr std::array CLEAR_AREA_ACTIONS{ ClearArea::Kill, ClearArea::Pacify, ClearArea::Resurrect };

    std::string_view clearAreaId(ClearArea what);

    /**
     * What decides whether Clear the area takes an actor: dead, placed dead by its plugin, which the game does not
     * resurrect, at peace already, with the player as a companion, or needed by a quest.
     */
    struct ActorFacts
    {
        bool dead = false;
        bool placedDead = false;
        bool pacified = false;
        bool companion = false;
        bool questCritical = false;
    };

    /**
     * Whether Clear the area takes an actor, leaves it out though it would act on it, or has nothing to do with it.
     */
    enum class Taken : std::uint8_t
    {
        Yes,
        LeftOut,
        Nothing
    };

    Taken takes(ClearArea what, const ActorFacts& actor);

    /**
     * A name and how many have it.
     */
    struct NameCount
    {
        std::string name;
        std::size_t count = 0;

        friend bool operator==(const NameCount&, const NameCount&) = default;
    };

    std::vector<NameCount> countNames(const std::vector<std::string>& names);
}
