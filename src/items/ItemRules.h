#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "ItemIndex.h"

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace cheats_tools::items
{
    /**
     * A weapon record's animation type, by the game's own values (WEAPON_TYPE), which the melee and explosives rules go
     * by, as a keyword misses mods' dummies.
     */
    enum class WeaponKind : std::uint8_t
    {
        HandToHand = 0,
        OneHandSword = 1,
        OneHandDagger = 2,
        OneHandAxe = 3,
        OneHandMace = 4,
        TwoHandSword = 5,
        TwoHandAxe = 6,
        Bow = 7,
        Staff = 8,
        Gun = 9,
        Grenade = 10,
        Mine = 11,
        None = 0xFF,
    };

    /**
     * What the game's scan reads of an item record, with no rule applied: the rules decide by these alone, so a test
     * states a record without the game. A field of another record type than the item's is left as it is.
     */
    struct ItemFacts
    {
        // the browser's type of the record's form type
        ItemType type = ItemType::Misc;
        // its name as the game has it
        std::string_view name;
        // its keywords: how many, the groups they put it in (groupsOfKeyword of each) and the weapon traits they give
        // (traitsOfKeyword of each)
        std::size_t keywords = 0;
        std::uint64_t keywordGroups = 0;
        std::uint32_t keywordTraits = 0;
        // the record's own non-playable flag: an armor's record flag, a weapon's or an ammo's data flag
        bool flaggedNotPlayable = false;
        // its model, where its record type has one of its own (armor has its models per body): none for no such
        // record type, empty for a record with no model
        std::optional<std::string_view> model;

        // a weapon: its animation type, and its flags Can't drop, Not used in normal combat and Non-hostile
        WeaponKind weaponKind = WeaponKind::None;
        bool cantDrop = false;
        bool notUsedInCombat = false;
        bool nonHostile = false;

        // an armor: its rating, whether it has an armor addon to wear, whether a race or an NPC has it as its skin,
        // whether it is made for the player's race, and whether it has the keyword of armor only creatures wear
        // (isCreatureOnlyKeyword)
        std::uint32_t armorRating = 0;
        bool hasArmorAddon = false;
        bool skin = false;
        bool forPlayerRace = false;
        bool creatureOnly = false;

        // an aid item: its data flag that it is a medicine
        bool medicine = false;

        // a book: its data flag that it adds a perk as it is read, and whether it has that perk
        bool addsPerkFlag = false;
        bool teachesPerk = false;

        // a misc item: whether a component record has it as its scrap item, and its value and weight
        bool scrapOfComponent = false;
        std::int32_t value = 0;
        float weight = 0.0f;
    };

    /**
     * What the rules make of an item: the groups it is in (a bit for each place in itemGroups), its weapon traits
     * (weapon_traits), and whether it is a mod's data record or a quest item, which the config hides.
     */
    struct ItemClass
    {
        std::uint64_t groups = 0;
        std::uint32_t traits = 0;
        bool data = false;
    };

    const std::vector<ItemGroupDef>& itemGroups();
    std::uint64_t groupsOfKeyword(std::string_view editorId);
    std::uint32_t traitsOfKeyword(std::string_view editorId);
    bool isCreatureOnlyKeyword(std::string_view editorId);
    std::optional<ItemClass> classify(const ItemFacts& facts);
}
