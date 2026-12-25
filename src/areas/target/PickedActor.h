#pragma once

#include <cstdint>
#include <string>

namespace cheats_tools::areas::target
{
    /**
     * What an action on the picked actor asks of it.
     */
    enum class Needs : std::uint8_t
    {
        // only that it is in memory, as a flag of it needs
        Actor,
        // alive and not disabled, wherever it is
        Living,
        // loaded near the player, alive or dead
        Alive,
        Dead
    };

    RE::NiPointer<RE::Actor> pickedActor();
    std::string whyNotActor(Needs needs);
    std::string pickedName();
}
