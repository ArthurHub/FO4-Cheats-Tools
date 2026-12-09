#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::player
{
    // the cheats through the perk entry-point hook, temporary, each with `on`
    inline constexpr auto ONE_SHOT_KILL = "player.oneShotKill";
    inline constexpr auto ALWAYS_CRITICAL = "player.alwaysCritical";
    inline constexpr auto NO_SPREAD = "player.noSpread";
    inline constexpr auto NO_SWAY = "player.noSway";
    inline constexpr auto LONGER_CHEMS = "player.longerChems";
    inline constexpr auto PERFECT_VATS = "player.perfectVats";
    inline constexpr auto MORE_STORED_CRITICALS = "player.moreStoredCriticals";
    inline constexpr auto PERFECT_STEALTH = "player.perfectStealth";
    inline constexpr auto EASY_LOCKPICKING = "player.easyLockpicking";

    // the magnitudes' stops and defaults, as their rows have them: a chem's duration, times, and the VATS criticals
    // stored
    inline constexpr std::array<int, 5> CHEM_DURATION_STOPS{ 5, 10, 25, 50, 100 };
    inline constexpr int CHEM_DURATION_DEFAULT = 5;
    inline constexpr std::array<int, 7> STORED_CRITICALS_STOPS{ 4, 5, 10, 25, 100, 1000, 9999 };
    inline constexpr int STORED_CRITICALS_DEFAULT = 10;

    /**
     * Where a result's value comes from: fixed, or a magnitude the player sets.
     */
    enum class Magnitude
    {
        None,
        ChemDuration,
        StoredCriticals
    };

    /**
     * How a result's value meets the game's: written over it, or multiplying it.
     */
    enum class ResultMode : std::uint8_t
    {
        Set,
        Multiply
    };

    /**
     * When a result applies: at every call for the player, or only where the call's first filter argument after the
     * owner is a chem (an ALCH with the ObjectTypeChem keyword), as Chemist's condition limits its spell duration.
     */
    enum class ResultCondition : std::uint8_t
    {
        Always,
        ChemSpell
    };

    /**
     * One result a hook cheat gives the player: the entry point, by its place in the engine's table
     * (`BGSEntryPoint::ENTRY_POINT`), the value, fixed or the magnitude's, how it meets the game's, and when it applies.
     */
    struct HookResult
    {
        std::uint32_t entryPoint = 0;
        float value = 0.0f;
        Magnitude magnitude = Magnitude::None;
        ResultMode mode = ResultMode::Set;
        ResultCondition condition = ResultCondition::Always;
    };

    /**
     * A cheat through the hook: its action's id, its results, whether the game reads them as it equips a weapon and keeps
     * them (`atEquip`, so the cheat equips the held weapon again) or as the player's perk entries change (`atPerkUpdate`,
     * so the cheat has the player read them again), and whether it is flat's alone.
     */
    struct HookCheat
    {
        std::string_view id;
        std::vector<HookResult> results;
        bool atEquip = false;
        bool atPerkUpdate = false;
        bool flatOnly = false;
    };

    /**
     * The magnitudes set now, as the config has them.
     */
    struct Magnitudes
    {
        int chemDuration = CHEM_DURATION_DEFAULT;
        int storedCriticals = STORED_CRITICALS_DEFAULT;
    };

    const std::vector<HookCheat>& hookCheats();
    std::vector<const HookCheat*> hookCheatsFor(bool vr);
    const HookCheat* findHookCheat(std::string_view id);
    float resultValue(const HookResult& result, const Magnitudes& magnitudes);
    int nearestStop(std::span<const int> stops, int value);
}
