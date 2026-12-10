#include "HookCheats.h"

#include <algorithm>
#include <cstdlib>

namespace cheats_tools::player
{
    namespace
    {
        // the entry points, by their place in the engine's table (CommonLibF4VR's BGSEntryPoint::ENTRY_POINT, and the
        // table devbench's cheats lists from the game)
        constexpr std::uint32_t CRITICAL_HIT_CHANCE = 0x01;
        constexpr std::uint32_t IGNORE_BROKEN_LOCK = 0x10;
        constexpr std::uint32_t ATTACK_DAMAGE = 0x23;
        constexpr std::uint32_t LOCKPICK_SWEET_SPOT = 0x3B;
        constexpr std::uint32_t SPELL_DURATION = 0x1E;
        constexpr std::uint32_t TYPED_ATTACK_DAMAGE = 0x5D;
        constexpr std::uint32_t PLAYER_EXPLOSION_DAMAGE = 0x63;
        constexpr std::uint32_t ACTOR_SCOPE_STABILITY = 0x66;
        constexpr std::uint32_t VATS_FILL_CRITICAL_BAR_ON_HIT = 0x6C;
        constexpr std::uint32_t VATS_CRITICAL_COUNT = 0x6E;
        constexpr std::uint32_t VATS_CRITICAL_CHARGE = 0x77;
        constexpr std::uint32_t VATS_HEAD_SHOT_CHANCE = 0x7A;
        constexpr std::uint32_t VATS_HIT_CHANCE = 0x7B;
        constexpr std::uint32_t SET_UNDETECTABLE = 0x80;
        constexpr std::uint32_t CONE_OF_FIRE_MULT = 0x86;
        constexpr std::uint32_t VATS_CRITICAL_FILL_CHANCE_ON_BANK = 0x89;
        constexpr std::uint32_t VATS_CRITICAL_FILL_CHANCE_ON_USE = 0x8A;

        // Cheat Terminal's "infinite" value, 2^31 (0x4F000000)
        constexpr float UNLIMITED = 2147483648.0f;
        // a chance or a stability at its full, as Cheat Terminal's perks set them
        constexpr float FULL = 100.0f;
        constexpr float YES = 1.0f;
    }

    /**
     * Every cheat through the hook, with the entry points and values of Cheat Terminal's perks (Modding-Reference F4VR
     * Analysis/silver/Cheat-Terminal_RE_REFERENCE.md, the perk entry-point table), each written over the game's result
     * for the player alone. Longer chems is not Cheat Terminal's, which multiplies kModifyPositiveChemDuration, where the
     * game passes 0 and no chem's duration comes from: it multiplies Mod Spell Duration for a chem, as vanilla Chemist
     * does (found in the game: Buffout's effects keep their 300 s whatever 0x0D gives). No spread is flat's alone: a VR
     * player's shots take no cone of fire (the Submachine Gun's cone times 20 through the hook still put every shot where
     * the gun points, tried in the headset); the game reads the cone as a weapon is equipped, so it is `atEquip`. No sway
     * is flat's alone too: in VR the player's hands are the sway, and holding the breath smooths them. The
     * stored criticals' count is read only as the player's perk entries change (PlayerCharacter's PerkEntryUpdatedEvent
     * sink, in VR and flat 1.10.163, 1.10.984 and 1.11.240), so More stored criticals is `atPerkUpdate`.
     */
    const std::vector<HookCheat>& hookCheats()
    {
        static const std::vector<HookCheat> cheats{
            { .id = ONE_SHOT_KILL, .results = { { ATTACK_DAMAGE, UNLIMITED }, { TYPED_ATTACK_DAMAGE, UNLIMITED }, { PLAYER_EXPLOSION_DAMAGE, UNLIMITED } } },
            { .id = ALWAYS_CRITICAL, .results = { { CRITICAL_HIT_CHANCE, FULL } } },
            { .id = NO_SPREAD, .results = { { CONE_OF_FIRE_MULT, 0.0f } }, .atEquip = true, .flatOnly = true },
            { .id = NO_SWAY, .results = { { ACTOR_SCOPE_STABILITY, FULL } }, .flatOnly = true },
            { .id = LONGER_CHEMS,
                .results = { { .entryPoint = SPELL_DURATION, .magnitude = Magnitude::ChemDuration, .mode = ResultMode::Multiply, .condition = ResultCondition::ChemSpell } } },
            { .id = PERFECT_VATS, .results = { { VATS_HIT_CHANCE, FULL }, { VATS_HEAD_SHOT_CHANCE, FULL } } },
            { .id = MORE_STORED_CRITICALS,
                .results = { { VATS_CRITICAL_COUNT, 0.0f, Magnitude::StoredCriticals },
                    { VATS_FILL_CRITICAL_BAR_ON_HIT, UNLIMITED },
                    { VATS_CRITICAL_CHARGE, UNLIMITED },
                    { VATS_CRITICAL_FILL_CHANCE_ON_USE, UNLIMITED },
                    { VATS_CRITICAL_FILL_CHANCE_ON_BANK, UNLIMITED } },
                .atPerkUpdate = true },
            { .id = PERFECT_STEALTH, .results = { { SET_UNDETECTABLE, YES } } },
            { .id = EASY_LOCKPICKING, .results = { { LOCKPICK_SWEET_SPOT, FULL }, { IGNORE_BROKEN_LOCK, YES } } },
        };
        return cheats;
    }

    /**
     * The hook's cheats a game has: VR leaves out those that are flat's alone.
     */
    std::vector<const HookCheat*> hookCheatsFor(const bool vr)
    {
        std::vector<const HookCheat*> cheats;
        for (const auto& cheat : hookCheats()) {
            if (!vr || !cheat.flatOnly) {
                cheats.push_back(&cheat);
            }
        }
        return cheats;
    }

    /**
     * The hook cheat of an action's id, none where the action is not one.
     */
    const HookCheat* findHookCheat(const std::string_view id)
    {
        const auto& cheats = hookCheats();
        const auto found = std::ranges::find(cheats, id, &HookCheat::id);
        return found == cheats.end() ? nullptr : &*found;
    }

    /**
     * The value a result writes or multiplies by: its own, or its magnitude's.
     */
    float resultValue(const HookResult& result, const Magnitudes& magnitudes)
    {
        switch (result.magnitude) {
        case Magnitude::ChemDuration:
            return static_cast<float>(magnitudes.chemDuration);
        case Magnitude::StoredCriticals:
            return static_cast<float>(magnitudes.storedCriticals);
        case Magnitude::None:
            break;
        }
        return result.value;
    }

    /**
     * The stop nearest a value, the lower of two as near: a magnitude the config has off its row's stops.
     */
    int nearestStop(const std::span<const int> stops, const int value)
    {
        int nearest = stops.front();
        for (const auto stop : stops) {
            if (std::abs(stop - value) < std::abs(nearest - value)) {
                nearest = stop;
            }
        }
        return nearest;
    }
}
