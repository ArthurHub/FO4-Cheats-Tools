#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>
#include <string_view>

#include "items/ItemParts.h"
#include "items/ItemRules.h"

using namespace cheats_tools::items;

namespace
{
    /**
     * A group's bit by its id, as an item's groups have it.
     */
    std::uint64_t group(const std::string_view id)
    {
        const auto& groups = itemGroups();
        const auto found = std::ranges::find(groups, id, &ItemGroupDef::id);
        REQUIRE(found != groups.end());
        return 1ull << (found - groups.begin());
    }

    /**
     * A record the rules take as an item, of a type: named, with a model where its record type has one.
     */
    ItemFacts item(const ItemType type, const std::string_view name = "10mm Pistol")
    {
        ItemFacts facts{ .type = type, .name = name };
        if (type == ItemType::Armor) {
            facts.hasArmorAddon = true;
            facts.forPlayerRace = true;
        } else {
            facts.model = "Weapons\\10mmPistol\\10mmPistol.nif";
        }
        if (type == ItemType::Misc) {
            facts.value = 10;
            facts.weight = 0.5f;
        }
        return facts;
    }

    /**
     * An item with the groups and traits of some keywords, by their editor IDs, as the scan gives them.
     */
    ItemFacts withKeywords(ItemFacts facts, const std::initializer_list<std::string_view> editorIds)
    {
        for (const auto id : editorIds) {
            ++facts.keywords;
            facts.keywordGroups |= groupsOfKeyword(id);
            facts.keywordTraits |= traitsOfKeyword(id);
            facts.creatureOnly = facts.creatureOnly || isCreatureOnlyKeyword(id);
        }
        return facts;
    }

    std::uint64_t groupsOf(const ItemFacts& facts)
    {
        const auto found = classify(facts);
        REQUIRE(found);
        return found->groups;
    }
}

TEST_CASE("ItemRules: a keyword puts an item in its groups by its editor ID, whatever its case, or by its start")
{
    CHECK(groupsOfKeyword("WeaponTypeBallistic") == group("weapons.ballistic"));
    CHECK(groupsOfKeyword("weapontypeballistic") == group("weapons.ballistic"));
    CHECK(groupsOfKeyword("WeaponTypePlasma") == group("weapons.energy"));
    CHECK(groupsOfKeyword("ObjectTypeNukaCola") == group("aid.drinks"));
    // an armor family's keywords start with its name, one for each piece
    CHECK(groupsOfKeyword("ma_armor_Combat_Torso") == group("armor.combat"));
    CHECK(groupsOfKeyword("DLC03_ma_armor_Marine_Helmet") == group("armor.marine"));
    CHECK(groupsOfKeyword("SS2_Tag_CityPlan") == group("misc.data"));
    CHECK(groupsOfKeyword("WeaponTypeBallisticExtra") == 0);
    CHECK(groupsOfKeyword("ma_armor") == 0);
    CHECK(groupsOfKeyword("") == 0);
}

TEST_CASE("ItemRules: the groups are those of the Type list, each under its type")
{
    const auto& groups = itemGroups();

    REQUIRE(groups.size() <= 64);
    CHECK(groups.front().id == "weapons.ballistic");
    CHECK(groups.front().type == ItemType::Weapon);
    CHECK(std::ranges::find(groups, "misc.data", &ItemGroupDef::id)->type == ItemType::Misc);
}

TEST_CASE("ItemRules: an item keeps only the groups of its own type")
{
    // a misc item with a food keyword is in no aid group
    const auto misc = classify(withKeywords(item(ItemType::Misc), { "ObjectTypeFood" }));

    REQUIRE(misc);
    CHECK(misc->groups == 0);
    CHECK(groupsOf(withKeywords(item(ItemType::Aid), { "ObjectTypeFood" })) == group("aid.food"));
}

TEST_CASE("ItemRules: a weapon is an explosive or a melee weapon by its animation type, with its traits")
{
    auto grenade = item(ItemType::Weapon, "Fragmentation Grenade");
    grenade.weaponKind = WeaponKind::Grenade;
    auto mine = item(ItemType::Weapon, "Bottlecap Mine");
    mine.weaponKind = WeaponKind::Mine;
    auto knife = item(ItemType::Weapon, "Combat Knife");
    knife.weaponKind = WeaponKind::OneHandDagger;
    auto sledge = item(ItemType::Weapon, "Super Sledge");
    sledge.weaponKind = WeaponKind::TwoHandAxe;
    auto fist = withKeywords(item(ItemType::Weapon, "Power Fist"), { "WeaponTypeUnarmed" });
    fist.weaponKind = WeaponKind::HandToHand;
    auto gun = withKeywords(item(ItemType::Weapon), { "WeaponTypeBallistic" });
    gun.weaponKind = WeaponKind::Gun;

    CHECK(groupsOf(grenade) == group("weapons.explosives"));
    CHECK(classify(grenade)->traits == weapon_traits::GRENADE);
    CHECK(groupsOf(mine) == group("weapons.explosives"));
    CHECK(classify(mine)->traits == weapon_traits::MINE);
    CHECK(groupsOf(knife) == group("weapons.melee"));
    CHECK(classify(knife)->traits == weapon_traits::ONE_HANDED);
    CHECK(groupsOf(sledge) == group("weapons.melee"));
    CHECK(classify(sledge)->traits == weapon_traits::TWO_HANDED);
    // unarmed by its keyword, not the melee rule
    CHECK(groupsOf(fist) == group("weapons.unarmed"));
    CHECK(classify(fist)->traits == 0);
    CHECK(groupsOf(gun) == group("weapons.ballistic"));
}

TEST_CASE("ItemRules: a gun is a pistol by its type or its grip, a shotgun, or a rifle by any rifle type")
{
    CHECK(traitsOfKeyword("WeaponTypePistol") == weapon_traits::PISTOL);
    CHECK(traitsOfKeyword("AnimsGripPistol") == weapon_traits::PISTOL);
    CHECK(traitsOfKeyword("WeaponTypeShotgun") == weapon_traits::SHOTGUN);
    CHECK(traitsOfKeyword("WeaponTypeSniper") == weapon_traits::RIFLE);
    CHECK(traitsOfKeyword("weapontypegaussrifle") == weapon_traits::RIFLE);
    CHECK(traitsOfKeyword("WeaponTypeBallistic") == 0);

    auto pistol = withKeywords(item(ItemType::Weapon), { "WeaponTypeBallistic", "AnimsGripPistol" });
    pistol.weaponKind = WeaponKind::Gun;
    CHECK(classify(pistol)->traits == weapon_traits::PISTOL);
    // an armor has no weapon traits, whatever its keywords
    CHECK(classify(withKeywords(item(ItemType::Armor, "Vault Suit"), { "WeaponTypePistol" }))->traits == 0);
}

TEST_CASE("ItemRules: apparel is armor with no rating that is in no armor family")
{
    auto suit = item(ItemType::Armor, "Vault 111 Jumpsuit");
    auto ratedOutfit = item(ItemType::Armor, "Road Leathers");
    ratedOutfit.armorRating = 3;
    const auto chest = withKeywords(item(ItemType::Armor, "Combat Armor Chest Piece"), { "ma_armor_Combat_Torso" });
    // a family's piece with no rating, as a mod's, stays in its family alone
    CHECK(groupsOf(suit) == group("armor.apparel"));
    CHECK(groupsOf(ratedOutfit) == 0);
    CHECK(groupsOf(chest) == group("armor.combat"));
    CHECK(groupsOf(withKeywords(item(ItemType::Armor, "T-60 Helm"), { "ArmorTypePower" })) == group("armor.power"));
}

TEST_CASE("ItemRules: a medicine is a chem, and a magazine a book that adds a perk it has")
{
    auto radAway = item(ItemType::Aid, "RadAway");
    radAway.medicine = true;
    auto magazine = item(ItemType::Book, "Grognak the Barbarian");
    magazine.addsPerkFlag = true;
    magazine.teachesPerk = true;
    auto flagOnly = item(ItemType::Book, "Overdue Book");
    flagOnly.addsPerkFlag = true;

    CHECK(groupsOf(radAway) == group("aid.chems"));
    CHECK(groupsOf(item(ItemType::Aid, "Purified Water")) == 0);
    CHECK(groupsOf(magazine) == group("books.magazines"));
    CHECK(groupsOf(flagOnly) == 0);
    CHECK(groupsOf(item(ItemType::Book, "Holotape")) == 0);
}

TEST_CASE("ItemRules: a component is a component record's scrap item, and a data item a misc item with no keyword, value or weight")
{
    auto steel = item(ItemType::Misc, "Steel");
    steel.scrapOfComponent = true;
    auto cityPlan = item(ItemType::Misc, "City Plan");
    cityPlan.value = 0;
    cityPlan.weight = 0.0f;
    auto questNote = cityPlan;
    questNote.keywords = 1;
    auto freeButHeavy = cityPlan;
    freeButHeavy.weight = 1.0f;
    auto key = cityPlan;
    key.type = ItemType::Key;

    CHECK(groupsOf(steel) == group("misc.components"));
    CHECK_FALSE(classify(steel)->data);
    CHECK(groupsOf(cityPlan) == group("misc.data"));
    CHECK(classify(cityPlan)->data);
    CHECK(groupsOf(questNote) == 0);
    CHECK(groupsOf(freeButHeavy) == 0);
    // a mod's tagged data record, whatever its value
    CHECK(classify(withKeywords(item(ItemType::Misc, "Plot Plan"), { "SS2_Tag_PlotPlan" }))->data);
    // a key is no data item: most have no value and no weight
    CHECK(groupsOf(key) == 0);
    CHECK_FALSE(classify(key)->data);
}

TEST_CASE("ItemRules: a record flagged non-playable or with no name is no item")
{
    auto flagged = item(ItemType::Weapon);
    flagged.flaggedNotPlayable = true;

    CHECK_FALSE(classify(flagged));
    CHECK_FALSE(classify(item(ItemType::Weapon, "")));
    CHECK(classify(item(ItemType::Weapon)));
}

TEST_CASE("ItemRules: a name needs a letter or a digit after its sorting tag")
{
    CHECK_FALSE(classify(item(ItemType::Misc, "---")));
    CHECK_FALSE(classify(item(ItemType::Misc, "[Scrap] ---")));
    // a name that is nothing but a tag is kept whole, so its letters count
    CHECK(classify(item(ItemType::Misc, "[Settings] ")));
    CHECK(classify(item(ItemType::Misc, "[Aid] Stimpak")));
    CHECK(classify(item(ItemType::Misc, "44")));
    // a name in another script, in UTF-8
    CHECK(classify(item(ItemType::Misc, "\xD0\x9F\xD0\xB0\xD1\x82\xD1\x80\xD0\xBE\xD0\xBD")));
}

TEST_CASE("ItemRules: a weapon that cannot be dropped, is not used in combat and is not hostile is a mod's data record")
{
    auto plan = item(ItemType::Weapon, "Building Plan");
    plan.cantDrop = plan.notUsedInCombat = plan.nonHostile = true;
    auto questWeapon = item(ItemType::Weapon, "Quest Pistol");
    questWeapon.cantDrop = true;

    CHECK_FALSE(classify(plan));
    CHECK(classify(questWeapon));
}

TEST_CASE("ItemRules: armor needs an addon to wear, and is not a creature's own")
{
    auto noAddon = item(ItemType::Armor, "Dummy Armor");
    noAddon.hasArmorAddon = false;
    // the Mirelurk King's skin: a race's skin made for its race, with a name and no flag
    auto creatureSkin = item(ItemType::Armor, "Mirelurk King");
    creatureSkin.skin = true;
    creatureSkin.forPlayerRace = false;
    // an NPC's skin that is a human outfit stays, as Army Fatigues
    auto humanSkin = item(ItemType::Armor, "Army Fatigues");
    humanSkin.skin = true;
    // an outfit made for another race that is nobody's skin stays, as Dogmeat's bandana
    auto dogArmor = item(ItemType::Armor, "Red Bandana");
    dogArmor.forPlayerRace = false;
    const auto harness = withKeywords(item(ItemType::Armor, "Super Mutant Harness"), { "playerCannotEquip" });

    CHECK_FALSE(classify(noAddon));
    CHECK_FALSE(classify(creatureSkin));
    CHECK(classify(humanSkin));
    CHECK(classify(dogArmor));
    CHECK_FALSE(classify(harness));
    // the keyword keeps only armor out
    CHECK(classify(withKeywords(item(ItemType::Misc, "Mutant Thing"), { "playerCannotEquip" })));
}

TEST_CASE("ItemRules: a record with a model of its own needs one that is not an editor marker")
{
    // Survival's effects are aid records with a name and no model
    auto hungry = item(ItemType::Aid, "Hungry");
    hungry.model = "";
    auto marker = item(ItemType::Misc, "Plot Data");
    marker.model = "Markers\\MarkerX.nif";
    auto helper = item(ItemType::Misc, "Helper");
    helper.model = "SS2/Helper-Marker.nif";
    auto markerFolder = item(ItemType::Misc, "Flag");
    markerFolder.model = "Markers\\Flag.nif";
    auto noModelType = item(ItemType::Misc, "Thing");
    noModelType.model.reset();

    CHECK_FALSE(classify(hungry));
    CHECK_FALSE(classify(marker));
    CHECK_FALSE(classify(helper));
    // by its file's name, not its folder's
    CHECK(classify(markerFolder));
    CHECK(classify(noModelType));
}
