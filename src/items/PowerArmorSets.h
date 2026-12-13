#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::items
{
    // the prefix of the keywords that name a power armor piece's family (dn_PowerArmor_T45) and its slot (dn_PowerArmor_Helmet)
    inline constexpr std::string_view POWER_ARMOR_KEYWORD_PREFIX = "dn_PowerArmor_";

    /**
     * The six slots of a power armor set, in the order a set lists them.
     */
    enum class PowerArmorSlot : std::uint8_t
    {
        Helmet,
        Torso,
        LeftArm,
        RightArm,
        LeftLeg,
        RightLeg,
    };

    inline constexpr std::size_t POWER_ARMOR_SLOTS = 6;

    /**
     * A power armor piece as the game's scan gives it: its form ID, its plugin's file name and place in the load order,
     * its form ID within the plugin, its name, and its keywords' editor IDs.
     */
    struct PowerArmorPiece
    {
        std::uint32_t formId = 0;
        std::string plugin;
        std::size_t pluginRank = 0;
        std::uint32_t localId = 0;
        std::string name;
        std::vector<std::string> keywords;
    };

    /**
     * A family of power armor, the pieces that share its keyword (dn_PowerArmor_T45): its id (the keyword's token,
     * `T45`), its name ("T-45"), and the places of its pieces in each slot, in the order a set picks them (the earliest
     * plugin in the load order first, then the lowest form ID). A family with a piece in every slot is a set.
     */
    struct PowerArmorFamily
    {
        std::string id;
        std::string name;
        std::array<std::vector<std::size_t>, POWER_ARMOR_SLOTS> pieces;

        [[nodiscard]] bool complete() const;
        [[nodiscard]] std::optional<std::size_t> setPiece(PowerArmorSlot slot) const;
    };

    std::string_view powerArmorSlotId(PowerArmorSlot slot);
    std::optional<PowerArmorSlot> powerArmorSlotOfKeyword(std::string_view keyword);
    std::string powerArmorFamilyName(std::string_view id);

    /**
     * The load order's power armor by family, built once from the game's scan: the families in name order, and the
     * pieces that name no family or no slot, which belong to no set.
     */
    class PowerArmorSets
    {
    public:
        // no power armor, of a game whose data has not been read
        PowerArmorSets() = default;
        explicit PowerArmorSets(std::vector<PowerArmorPiece> pieces);

        [[nodiscard]] const std::vector<PowerArmorPiece>& pieces() const
        {
            return _pieces;
        }

        [[nodiscard]] const std::vector<PowerArmorFamily>& families() const
        {
            return _families;
        }

        [[nodiscard]] const std::vector<std::size_t>& loose() const
        {
            return _loose;
        }

        [[nodiscard]] std::vector<const PowerArmorFamily*> sets() const;
        [[nodiscard]] const PowerArmorFamily* find(std::string_view id) const;

    private:
        std::vector<PowerArmorPiece> _pieces;
        std::vector<PowerArmorFamily> _families;
        std::vector<std::size_t> _loose;
    };
}
