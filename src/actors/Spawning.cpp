#include "Spawning.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

namespace
{
    using cheats_tools::actors::NpcType;

    /**
     * Whether two keyword editor IDs are the same, case ignored, as the game compares them.
     */
    bool sameId(const std::string_view a, const std::string_view b)
    {
        return std::ranges::equal(a, b, [](const char x, const char y) {
            return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
        });
    }

    // the actor type keywords by kind, the first that a race has deciding: a synth's and a ghoul's race also have
    // ActorTypeNPC, a robot's ActorTypeRobot alone. Robots take the machines with a type of their own (turrets, Liberty
    // Prime) and vertibirds, whose race has only isVertibird; super mutants their behemoths. Far Harbor's creature races
    // (fog crawlers, hermit crabs) have no actor type, only the DLC's achievement keyword, checked last
    constexpr std::array<std::pair<std::string_view, NpcType>, 13> TYPE_KEYWORDS{ { { "ActorTypeSynth", NpcType::Synths },
        { "ActorTypeRobot", NpcType::Robots },
        { "ActorTypeTurret", NpcType::Robots },
        { "ActorTypeLibertyPrime", NpcType::Robots },
        { "isVertibird", NpcType::Robots },
        { "ActorTypeGhoul", NpcType::Ghouls },
        { "ActorTypeFeralGhoul", NpcType::Ghouls },
        { "ActorTypeSuperMutant", NpcType::SuperMutants },
        { "ActorTypeSuperMutantBehemoth", NpcType::SuperMutants },
        { "ActorTypeNPC", NpcType::Humans },
        { "ActorTypeCreature", NpcType::Creatures },
        { "ActorTypeAnimal", NpcType::Creatures },
        { "DLC03AchievementCreaturesKeyword", NpcType::Creatures } } };
}

namespace cheats_tools::actors
{
    /**
     * An NPC's kind from its race's keywords' editor IDs: the first kind of TYPE_KEYWORDS the race has, else Other.
     */
    NpcType npcTypeOf(const std::vector<std::string_view>& raceKeywords)
    {
        for (const auto& [keyword, type] : TYPE_KEYWORDS) {
            if (std::ranges::any_of(raceKeywords, [&](const std::string_view id) {
                    return sameId(id, keyword);
                })) {
                return type;
            }
        }
        return NpcType::Other;
    }

    std::string_view npcTypeId(const NpcType type)
    {
        return NPC_TYPE_IDS[static_cast<std::size_t>(type)];
    }

    /**
     * A disposition by its id (ally, default, foe); none for any other.
     */
    std::optional<Disposition> dispositionById(const std::string_view id)
    {
        const auto found = std::ranges::find(DISPOSITION_IDS, id);
        if (found == DISPOSITION_IDS.end()) {
            return std::nullopt;
        }
        return static_cast<Disposition>(found - DISPOSITION_IDS.begin());
    }

    std::string_view dispositionId(const Disposition disposition)
    {
        return DISPOSITION_IDS[static_cast<std::size_t>(disposition)];
    }

    /**
     * Where each actor of a spawn of `count` stands: in rows of ROW_SIZE across the player's facing, the first row
     * FIRST_ROW_DISTANCE ahead and each next one ROW_SPACING further, each row centered, its actors COLUMN_SPACING
     * apart. The count is held to 1 to MAX_SPAWN_COUNT.
     */
    std::vector<SpawnSpot> spawnSpots(const int count)
    {
        const int total = std::clamp(count, 1, MAX_SPAWN_COUNT);
        std::vector<SpawnSpot> spots;
        spots.reserve(static_cast<std::size_t>(total));
        for (int i = 0; i < total; ++i) {
            const int row = i / ROW_SIZE;
            const int inRow = (std::min)(ROW_SIZE, total - row * ROW_SIZE);
            const float column = static_cast<float>(i % ROW_SIZE) - static_cast<float>(inRow - 1) / 2.0f;
            spots.push_back({ .forward = FIRST_ROW_DISTANCE + static_cast<float>(row) * ROW_SPACING, .right = column * COLUMN_SPACING });
        }
        return spots;
    }

    /**
     * A spot as a world offset for a heading in radians: forward is (sin, cos) of the heading, as the game's angle z
     * turns clockwise from +y, and right is forward turned a quarter clockwise, (cos, -sin).
     */
    WorldOffset worldOffset(const SpawnSpot& spot, const float heading)
    {
        const float s = std::sin(heading);
        const float c = std::cos(heading);
        return { .x = spot.forward * s + spot.right * c, .y = spot.forward * c - spot.right * s };
    }

    /**
     * Where a power armor frame may stand, in the order tried: FRAME_ROWS rows, the first FIRST_ROW_DISTANCE ahead and
     * the next FRAME_SPACING further, each from the middle out, right before left (middle, right, left, two right, two
     * left), FRAME_SPACING apart.
     */
    std::vector<SpawnSpot> frameSpots()
    {
        std::vector<SpawnSpot> spots;
        for (int row = 0; row < FRAME_ROWS; ++row) {
            const float forward = FIRST_ROW_DISTANCE + static_cast<float>(row) * FRAME_SPACING;
            for (int i = 0; i < FRAME_ROW_SIZE; ++i) {
                const int step = (i + 1) / 2;
                const float side = i % 2 == 1 ? 1.0f : -1.0f;
                spots.push_back({ .forward = forward, .right = static_cast<float>(step) * side * FRAME_SPACING });
            }
        }
        return spots;
    }

    /**
     * The first of the frame spots with no frame within FRAME_CLEARANCE of it, on the ground's plane, for the frames
     * standing near, each as a world offset from the player, and the player's heading in radians; the first spot where
     * every one is taken.
     */
    SpawnSpot freeFrameSpot(const std::vector<WorldOffset>& frames, const float heading)
    {
        const auto spots = frameSpots();
        for (const auto& spot : spots) {
            const auto at = worldOffset(spot, heading);
            const bool taken = std::ranges::any_of(frames, [&](const WorldOffset& frame) {
                return std::hypot(frame.x - at.x, frame.y - at.y) < FRAME_CLEARANCE;
            });
            if (!taken) {
                return spot;
            }
        }
        return spots.front();
    }
}
