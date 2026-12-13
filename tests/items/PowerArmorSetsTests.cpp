#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "items/PowerArmorSets.h"

using namespace cheats_tools::items;

namespace
{
    // the slots' keywords, in the slots' order
    const std::vector<std::string> SLOT_KEYWORDS{ "dn_PowerArmor_Helmet",
        "dn_PowerArmor_Torso",
        "dn_PowerArmor_LeftArm",
        "dn_PowerArmor_RightArm",
        "dn_PowerArmor_LeftLeg",
        "dn_PowerArmor_RightLeg" };

    /**
     * A piece of a family in a slot, of a plugin at a rank, with the keywords the game's pieces have beside them.
     */
    PowerArmorPiece piece(const std::uint32_t formId, const std::string& family, const std::size_t slot, const std::size_t rank = 0)
    {
        return { .formId = formId,
            .plugin = rank == 0 ? "Fallout4.esm" : "DLCCoast.esm",
            .pluginRank = rank,
            .localId = formId & 0xFFFFFF,
            .name = family + " " + SLOT_KEYWORDS[slot].substr(14),
            .keywords = { "ArmorTypePower", "ma_PA_Lining", "dn_PowerArmor_" + family, SLOT_KEYWORDS[slot], "ma_PA_" + family } };
    }

    /**
     * The six pieces of a family, form IDs from a base.
     */
    std::vector<PowerArmorPiece> fullFamily(const std::uint32_t base, const std::string& family, const std::size_t rank = 0)
    {
        std::vector<PowerArmorPiece> pieces;
        for (std::size_t slot = 0; slot < POWER_ARMOR_SLOTS; ++slot) {
            pieces.push_back(piece(base + static_cast<std::uint32_t>(slot), family, slot, rank));
        }
        return pieces;
    }
}

TEST_CASE("PowerArmorSets: pieces group by their family keyword, a family with all six slots a set, by name")
{
    auto pieces = fullFamily(0x154ABD, "T45");
    const auto x01 = fullFamily(0x154AC3, "X01");
    pieces.insert(pieces.end(), x01.begin(), x01.end());
    pieces.push_back(piece(0xC57B, "T60", 1));
    const PowerArmorSets sets(pieces);

    REQUIRE(sets.families().size() == 3);
    CHECK(sets.families()[0].id == "T45");
    CHECK(sets.families()[0].name == "T-45");
    CHECK(sets.families()[1].name == "T-60");
    CHECK(sets.families()[2].name == "X-01");
    const auto complete = sets.sets();
    REQUIRE(complete.size() == 2);
    CHECK(complete[0]->id == "T45");
    CHECK(complete[1]->id == "X01");
    CHECK(!sets.find("T60")->complete());
    CHECK(sets.find("t45") == &sets.families()[0]);
    CHECK(sets.find("Hellfire") == nullptr);
}

TEST_CASE("PowerArmorSets: a set takes each slot's piece of the earliest plugin, then the lowest form ID")
{
    std::vector<PowerArmorPiece> pieces;
    // a DLC's copy listed first, then a base game record of a higher form ID, then the base set
    pieces.push_back(piece(0x03043C7C, "T51", 0, 3));
    pieces.push_back(piece(0x1C0382, "T51", 0));
    const auto base = fullFamily(0x140C4E, "T51");
    pieces.insert(pieces.end(), base.begin(), base.end());
    const PowerArmorSets sets(pieces);

    const auto t51 = sets.find("T51");
    REQUIRE(t51);
    REQUIRE(t51->complete());
    CHECK(t51->pieces[0].size() == 3);
    CHECK(sets.pieces()[*t51->setPiece(PowerArmorSlot::Helmet)].formId == 0x140C4E);
    CHECK(sets.pieces()[t51->pieces[0][1]].formId == 0x1C0382);
    CHECK(sets.pieces()[t51->pieces[0][2]].formId == 0x03043C7C);
    CHECK(sets.pieces()[*t51->setPiece(PowerArmorSlot::RightLeg)].formId == 0x140C53);
}

TEST_CASE("PowerArmorSets: a piece with no family or no slot keyword is loose, in no family")
{
    auto noFamily = piece(0x5CCB, "T45", 1);
    noFamily.keywords = { "ArmorTypePower", "dn_PowerArmor_Torso", "ma_PA_Torso" };
    auto frame = piece(0x140D7B, "T45", 1);
    frame.keywords = { "ArmorTypePower" };
    auto noSlot = piece(0x897FC, "T45", 0);
    noSlot.keywords = { "ArmorTypePower", "dn_PowerArmor_T45" };
    const PowerArmorSets sets({ noFamily, frame, noSlot });

    CHECK(sets.families().empty());
    CHECK(sets.loose() == std::vector<std::size_t>{ 0, 1, 2 });
}

TEST_CASE("PowerArmorSets: a family's name puts a hyphen between a letter and the digit after it")
{
    CHECK(powerArmorFamilyName("T45") == "T-45");
    CHECK(powerArmorFamilyName("X01") == "X-01");
    CHECK(powerArmorFamilyName("Raider") == "Raider");
    CHECK(powerArmorFamilyName("MkII2") == "MkII-2");
    CHECK(powerArmorSlotId(PowerArmorSlot::LeftArm) == "LeftArm");
}

TEST_CASE("PowerArmorSets: a slot keyword names its slot, any case; a family's keyword and another kind name none")
{
    CHECK(powerArmorSlotOfKeyword("dn_PowerArmor_Helmet") == PowerArmorSlot::Helmet);
    CHECK(powerArmorSlotOfKeyword("dn_PowerArmor_LeftArm") == PowerArmorSlot::LeftArm);
    CHECK(powerArmorSlotOfKeyword("DN_POWERARMOR_rightleg") == PowerArmorSlot::RightLeg);
    CHECK_FALSE(powerArmorSlotOfKeyword("dn_PowerArmor_T45"));
    CHECK_FALSE(powerArmorSlotOfKeyword("dn_PowerArmor_"));
    CHECK_FALSE(powerArmorSlotOfKeyword("ArmorTypePower"));
}
