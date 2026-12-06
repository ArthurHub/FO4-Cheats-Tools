#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::actors
{
    // the most actors one spawn places
    inline constexpr int MAX_SPAWN_COUNT = 25;

    // the spawn's rows, in game units (1 unit is 1.428 cm): the first row about 3 m in front of the player, each next row
    // about 1.5 m further, the actors of a row about 1 m apart, five to a row
    inline constexpr float FIRST_ROW_DISTANCE = 210.0f;
    inline constexpr float ROW_SPACING = 105.0f;
    inline constexpr float COLUMN_SPACING = 70.0f;
    inline constexpr int ROW_SIZE = 5;

    // a power armor frame's spots, in game units: the first FIRST_ROW_DISTANCE ahead, the frames of a row about 1.5 m
    // apart, five to a row, two rows; a spot is taken while a frame stands within about 1.2 m of it
    inline constexpr float FRAME_SPACING = 105.0f;
    inline constexpr int FRAME_ROW_SIZE = 5;
    inline constexpr int FRAME_ROWS = 2;
    inline constexpr float FRAME_CLEARANCE = 84.0f;

    /**
     * An NPC's kind, by the actor type keyword of its race, so a mod's race joins its kind; Other for a race with none.
     */
    enum class NpcType : std::uint8_t
    {
        Humans,
        Ghouls,
        SuperMutants,
        Synths,
        Robots,
        Creatures,
        Other,
    };

    // the types by their ids, in the Type list's order
    inline constexpr std::array<std::string_view, 7> NPC_TYPE_IDS{ "humans", "ghouls", "superMutants", "synths", "robots", "creatures", "other" };

    /**
     * How a spawned actor stands to the player: Ally (in the player's faction), Default (as its record has it), Foe
     * (hostile and aggressive).
     */
    enum class Disposition : std::uint8_t
    {
        Ally,
        Default,
        Foe,
    };

    inline constexpr std::array<std::string_view, 3> DISPOSITION_IDS{ "ally", "default", "foe" };

    /**
     * Where one actor of a spawn stands, relative to the player: ahead along the player's facing, and to the right of it.
     */
    struct SpawnSpot
    {
        float forward = 0.0f;
        float right = 0.0f;
    };

    /**
     * A spot as a world offset from the player, for a heading in radians clockwise from the north (+y), as the game's.
     */
    struct WorldOffset
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    NpcType npcTypeOf(const std::vector<std::string_view>& raceKeywords);
    std::string_view npcTypeId(NpcType type);
    std::optional<Disposition> dispositionById(std::string_view id);
    std::string_view dispositionId(Disposition disposition);
    std::vector<SpawnSpot> spawnSpots(int count);
    WorldOffset worldOffset(const SpawnSpot& spot, float heading);
    std::vector<SpawnSpot> frameSpots();
    SpawnSpot freeFrameSpot(const std::vector<WorldOffset>& frames, float heading);
}
