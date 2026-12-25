#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "Spawning.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::actors
{
    // the actions that remove spawns, which the front page's rows run: one spawn (`spawn`, its number), and every one
    inline constexpr auto REMOVE_SPAWN_ACTION = "actors.removeSpawn";
    inline constexpr auto REMOVE_SPAWNED_ACTION = "actors.removeSpawned";

    /**
     * What a spawn placed: NPCs (Actors » Spawn), a power armor frame with its set (Items » Power armor), settlers given
     * to a settlement or a workbench (World » Workshops), a world object (World » Objects).
     */
    enum class SpawnKind : std::uint8_t
    {
        Npc,
        PowerArmor,
        Settler,
        Workbench,
        Object
    };

    /**
     * One Spawn or Place pressed: its number in the session, what it placed and the record placed (its form ID in this
     * game, name, plugin and form ID within it; a frame is named by its set), how many were asked and an NPC's
     * disposition, when and where (as the game side words them), and the references placed that are still there, by
     * form ID.
     */
    struct Spawn
    {
        int number = 0;
        SpawnKind kind = SpawnKind::Npc;
        std::uint32_t record = 0;
        std::string name;
        std::string plugin;
        std::uint32_t localId = 0;
        int count = 0;
        Disposition disposition = Disposition::Default;
        std::string when;
        std::string where;
        std::vector<std::uint32_t> references;
    };

    /**
     * A spawn's references as the game has them now, for the front page's help line: how many actors are dead, how many
     * in combat, how far the nearest is in meters (none while none is loaded), and whether the player is in a frame of it.
     */
    struct SpawnStates
    {
        int dead = 0;
        int inCombat = 0;
        std::optional<float> nearestMeters;
        bool worn = false;
    };

    /**
     * What the mod spawned in this session, a spawn per Spawn pressed, numbered from 1 in the order spawned. A reference
     * removed or gone drops out of its spawn, and a spawn left with none drops out of the list. Emptied when the session
     * ends, as the spawns saved with the game are the game's own after a load.
     */
    class SpawnRegistry
    {
    public:
        int add(Spawn spawn);

        [[nodiscard]] const std::vector<Spawn>& spawns() const
        {
            return _spawns;
        }

        [[nodiscard]] const Spawn* find(int number) const;
        [[nodiscard]] const Spawn* holding(std::uint32_t reference) const;
        [[nodiscard]] std::size_t referenceCount() const;
        bool forgetGone(const std::function<bool(std::uint32_t)>& gone);
        void drop(std::uint32_t reference);
        std::optional<std::vector<std::uint32_t>> remove(int number);
        void clear();

    private:
        std::vector<Spawn> _spawns;
        int _lastNumber = 0;
    };
}
