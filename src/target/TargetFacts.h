#pragma once

#include <cstdint>
#include <optional>
#include <string>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::target
{
    /**
     * Why a target needs care, which the target bar says after its name: a quest needs it, or the game keeps it for good.
     */
    enum class Care : std::uint8_t
    {
        None,
        QuestCritical,
        Persistent
    };

    /**
     * What the game says of a reference that decides whether it needs care: an actor that is essential, a quest object
     * of a quest's alias, a persistent reference, and whether the mod spawned it in this session.
     */
    struct CareFacts
    {
        bool essential = false;
        bool questObject = false;
        bool persistent = false;
        bool spawned = false;
    };

    /**
     * The picked reference as the target bar shows it: its name (its base's record type where it has none), form IDs, the
     * plugin that placed it or, for one made in the game, that its base is of, and its distance in meters, none while it is
     * not loaded.
     */
    struct TargetFacts
    {
        std::uint32_t formId = 0;
        std::uint32_t baseId = 0;
        std::string name;
        std::string plugin;
        bool actor = false;
        bool spawned = false;
        bool disabled = false;
        std::optional<float> meters;
        Care care = Care::None;
    };

    /**
     * The care a reference needs. What the mod spawned needs none for being persistent, as a power armor frame is placed.
     */
    constexpr Care careOf(const CareFacts& facts)
    {
        if (facts.essential || facts.questObject) {
            return Care::QuestCritical;
        }
        return facts.persistent && !facts.spawned ? Care::Persistent : Care::None;
    }
}
