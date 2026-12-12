#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "actions/ActionRegistry.h"

namespace cheats_tools::areas::world
{
    /**
     * A settler World » Workshops spawns: its id (its action's last part and its text's), the NPC record (a plugin's
     * form, a leveled one picks the variant), a second record picked at random half the time (none: 0), and whether the
     * workshop assigns it work (a brahmin works no job), as Cheat Terminal spawns them.
     */
    struct SettlerKind
    {
        std::string_view id;
        std::string_view plugin;
        std::uint32_t localId;
        std::uint32_t altLocalId;
        bool autoAssign;
    };

    inline constexpr std::array<SettlerKind, 15> SETTLERS{ { { "random", "Fallout4.esm", 0x020593, 0, true },
        { "male", "Fallout4.esm", 0x14CEA8, 0, true },
        { "female", "Fallout4.esm", 0x14CEA9, 0, true },
        { "ghoulMale", "Fallout4.esm", 0x0F8F28, 0, true },
        { "ghoulFemale", "Fallout4.esm", 0x0F8F29, 0x0FA7F5, true },
        { "guard", "Fallout4.esm", 0x1167A5, 0, true },
        { "minuteman", "Fallout4.esm", 0x0BB873, 0, true },
        { "minutemanMale", "Fallout4.esm", 0x1243D0, 0, true },
        { "minutemanFemale", "Fallout4.esm", 0x1243D1, 0, true },
        { "brahmin", "Fallout4.esm", 0x114A65, 0, false },
        { "farHarbor", "DLCCoast.esm", 0x01054D, 0, true },
        { "vaultTec", "DLCworkshop03.esm", 0x004AC7, 0, true },
        { "disciple", "DLCNukaWorld.esm", 0x007CEA, 0, true },
        { "operator", "DLCNukaWorld.esm", 0x00BE4B, 0, true },
        { "pack", "DLCNukaWorld.esm", 0x00BE4C, 0, true } } };

    /**
     * A workbench World » Workshops places: its id, its furniture record of Fallout4.esm, and whether it is placed only in
     * a settlement (the trade caravan post).
     */
    struct BenchKind
    {
        std::string_view id;
        std::uint32_t formId;
        bool settlementOnly;
    };

    inline constexpr std::array<BenchKind, 6> BENCHES{ { { "weapons", 0x17B3A4, false },
        { "armor", 0x12EA9B, false },
        { "powerArmor", 0x13BD08, false },
        { "chemistry", 0x1487C1, false },
        { "cooking", 0x0C79B4, false },
        { "caravan", 0x0A46FC, true } } };

    inline constexpr auto SETTLER_ACTION_PREFIX = "workshop.settler.";
    inline constexpr auto BENCH_ACTION_PREFIX = "workshop.bench.";
    inline constexpr auto HALVE_BUILD_SIZE = "workshop.halveBuildSize";
    inline constexpr auto DOUBLE_BUILD_SIZE = "workshop.doubleBuildSize";
    inline constexpr auto HAPPINESS = "workshop.happiness";
    inline constexpr auto REPAIR = "workshop.repair";
    inline constexpr auto COMPONENTS = "workshop.components";
    inline constexpr auto UNLOCKS = "workshop.unlocks";

    [[nodiscard]] std::string settlerActionId(const SettlerKind& settler);
    [[nodiscard]] std::string benchActionId(const BenchKind& bench);
    void registerWorkshopActions(actions::ActionRegistry& registry);
    void removeFromSettlement(bool settler, RE::TESObjectREFR& reference);
}
