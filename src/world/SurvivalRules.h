#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace cheats_tools::world
{
    /**
     * A Survival rule as World » Survival shows it: its id, the vanilla global the game reads it from (Fallout4.esm),
     * whether the row is on where the global is 0 (a rule that forbids, "no fast travel"), and its key in `[Survival]`
     * with the value Survival plays it at, which the config's default is.
     */
    struct SurvivalRule
    {
        std::string_view id;
        std::uint32_t globalFormId;
        bool onAtZero;
        std::string_view configKey;
        bool survivalDefault;
    };

    // HC_Rule_NoFastTravel, HC_Rule_NoLimbConditionHeal, HC_Rule_CompanionNoHeal, HC_Rule_DamageWhenEncumbered: 1 in a
    // Survival save, which a load sets again (checked in game)
    inline constexpr std::array<SurvivalRule, 4> SURVIVAL_RULES{ { { "fastTravel", 0x0000080D, true, "bFastTravel", false },
        { "stimpaksHealLimbs", 0x00000846, true, "bStimpaksHealLimbs", false },
        { "companionsHeal", 0x000008B1, true, "bCompanionsHeal", false },
        { "encumbranceEffects", 0x00000848, false, "bEncumbranceEffects", true } } };

    /**
     * The global's value of a rule's row on or off.
     */
    [[nodiscard]] constexpr float ruleGlobalValue(const SurvivalRule& rule, const bool on)
    {
        return on == rule.onAtZero ? 0.0f : 1.0f;
    }

    /**
     * Whether a rule's row is on for its global's value: the global read as off at 0 and on at anything else.
     */
    [[nodiscard]] constexpr bool ruleOn(const SurvivalRule& rule, const float globalValue)
    {
        const bool globalOn = globalValue > 0.5f;
        return rule.onAtZero ? !globalOn : globalOn;
    }

    /**
     * Whether any rule the config sets, by its place in SURVIVAL_RULES, differs from how Survival plays it: only then
     * has the mod a rule to write in a Survival save, and the config's rules count as using the mod.
     */
    [[nodiscard]] constexpr bool anyRuleSet(const std::array<bool, SURVIVAL_RULES.size()>& config)
    {
        for (std::size_t place = 0; place < SURVIVAL_RULES.size(); ++place) {
            if (config[place] != SURVIVAL_RULES[place].survivalDefault) {
                return true;
            }
        }
        return false;
    }

    // the respawn rows' stops, in days, which hold both modes' defaults (7 and 20, 35 and 80 in Survival)
    inline constexpr std::array<int, 11> RESPAWN_DAY_STOPS{ 1, 2, 3, 5, 7, 10, 14, 20, 35, 60, 80 };

    // the multipliers Survival's start-up writes to HC_HoursToRespawnCellMult and HC_HoursToRespawnCellClearedMult
    // (its shut-down writes 1)
    inline constexpr float SURVIVAL_CELL_MULT = 5.0f;
    inline constexpr float SURVIVAL_CLEARED_CELL_MULT = 4.0f;

    /**
     * The days a cell takes to respawn: the engine's hours (iHoursToRespawnCell, or iHoursToRespawnCellCleared) times
     * the multiplier global, as VR 0x1403A2B10 and 0x1403A2B40 compute them.
     */
    [[nodiscard]] constexpr float respawnDays(const int hours, const float multiplier)
    {
        return static_cast<float>(hours) * multiplier / 24.0f;
    }

    /**
     * The multiplier that makes a cell respawn after `days`; none where the game's hours are not positive.
     */
    [[nodiscard]] constexpr std::optional<float> respawnMultiplier(const float days, const int hours)
    {
        if (hours <= 0) {
            return std::nullopt;
        }
        return days * 24.0f / static_cast<float>(hours);
    }

    /**
     * The days the game itself gives a cell to respawn in the mode the save is in: its hours at the multiplier the
     * mode's start-up writes.
     */
    [[nodiscard]] constexpr float defaultRespawnDays(const int hours, const bool survival, const bool cleared)
    {
        return respawnDays(hours, survival ? (cleared ? SURVIVAL_CLEARED_CELL_MULT : SURVIVAL_CELL_MULT) : 1.0f);
    }
}
