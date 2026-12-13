#include "ItemRules.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <utility>

#include "ItemParts.h"

namespace
{
    using namespace cheats_tools::items;

    // the keyword of armor only creatures wear, as a super mutant's harness
    constexpr std::string_view PLAYER_CANNOT_EQUIP = "playerCannotEquip";

    // the group of misc items that are mods' data records and quest items, which the config hides
    constexpr auto DATA_GROUP = "misc.data";

    // a weight below this is no weight
    constexpr float NO_WEIGHT = 0.00001f;

    /**
     * The groups under each type, in the order the Type list shows them. A group is found by its keywords' editor IDs
     * (any of `keywords`, or one that starts with one of `prefixes`), so a mod's items that carry the vanilla keywords
     * join it; a group with neither is found by its own rule in groupsByRule. Checked against the game's items with
     * devbench's items and its keywords.
     */
    struct GroupRule
    {
        const char* id;
        ItemType type;
        std::vector<std::string_view> keywords;
        std::vector<std::string_view> prefixes;
    };

    const std::vector<GroupRule>& groupRules()
    {
        static const std::vector<GroupRule> rules{
            { .id = "weapons.ballistic", .type = ItemType::Weapon, .keywords = { "WeaponTypeBallistic" } },
            { .id = "weapons.energy",
                .type = ItemType::Weapon,
                .keywords = { "WeaponTypeLaser",
                    "WeaponTypePlasma",
                    "WeaponTypeGatlingLaser",
                    "WeaponTypeAlienBlaster",
                    "WeaponTypeCryolater",
                    "WeaponTypeGammaGun",
                    "dn_weap_EnergyGun" } },
            { .id = "weapons.explosives", .type = ItemType::Weapon },
            { .id = "weapons.heavy", .type = ItemType::Weapon, .keywords = { "WeaponTypeHeavyGun" } },
            { .id = "weapons.melee", .type = ItemType::Weapon },
            { .id = "weapons.unarmed", .type = ItemType::Weapon, .keywords = { "WeaponTypeUnarmed" } },
            { .id = "armor.apparel", .type = ItemType::Armor },
            { .id = "armor.combat", .type = ItemType::Armor, .prefixes = { "ma_armor_Combat" } },
            { .id = "armor.leather", .type = ItemType::Armor, .prefixes = { "ma_armor_Leather" } },
            { .id = "armor.metal", .type = ItemType::Armor, .prefixes = { "ma_armor_Metal" } },
            { .id = "armor.raider", .type = ItemType::Armor, .prefixes = { "ma_armor_Raider" } },
            { .id = "armor.synth", .type = ItemType::Armor, .prefixes = { "ma_armor_Synth" } },
            { .id = "armor.marine", .type = ItemType::Armor, .prefixes = { "DLC03_ma_armor_Marine" } },
            { .id = "armor.trapper", .type = ItemType::Armor, .prefixes = { "DLC03_ma_armor_Trapper" } },
            { .id = "armor.disciples", .type = ItemType::Armor, .prefixes = { "DLC04_ma_armor_Disciples" } },
            { .id = "armor.operators", .type = ItemType::Armor, .prefixes = { "DLC04_ma_armor_Operators" } },
            { .id = "armor.pack", .type = ItemType::Armor, .prefixes = { "DLC04_ma_armor_Pack" } },
            { .id = "armor.power", .type = ItemType::Armor, .keywords = { "ArmorTypePower" } },
            { .id = "aid.chems", .type = ItemType::Aid, .keywords = { "ObjectTypeChem", "ObjectTypeStimpak" } },
            { .id = "aid.food", .type = ItemType::Aid, .keywords = { "ObjectTypeFood" } },
            { .id = "aid.drinks", .type = ItemType::Aid, .keywords = { "ObjectTypeDrink", "ObjectTypeWater", "ObjectTypeAlcohol", "ObjectTypeNukaCola", "ObjectTypeCaffeinated" } },
            { .id = "books.magazines", .type = ItemType::Book },
            { .id = "misc.components", .type = ItemType::Misc },
            { .id = "misc.bobbleheads", .type = ItemType::Misc, .keywords = { "BobbleheadKeyword" } },
            // Sim Settlements 2's and Workshop Framework's data records carry their tag keywords; quest items by rule
            { .id = DATA_GROUP, .type = ItemType::Misc, .prefixes = { "SS2_Tag_", "SS2C2_Tag_", "SS2C3_Tag_", "SS2C2_C3_Tag_", "WSFW_Tag_" } },
        };
        return rules;
    }

    std::uint64_t groupBit(const std::string_view id)
    {
        const auto& rules = groupRules();
        for (std::size_t i = 0; i < rules.size(); ++i) {
            if (rules[i].id == id) {
                return 1ull << i;
            }
        }
        return 0;
    }

    /**
     * The groups of a type, as bits, so an item keeps only the groups of its own type: a misc item with a food keyword
     * is in no aid group.
     */
    std::uint64_t groupsOfType(const ItemType type)
    {
        const auto& rules = groupRules();
        std::uint64_t bits = 0;
        for (std::size_t i = 0; i < rules.size(); ++i) {
            if (rules[i].type == type) {
                bits |= 1ull << i;
            }
        }
        return bits;
    }

    char lower(const char c)
    {
        return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }

    /**
     * Whether two editor IDs are the same, whatever their case, as the game compares them.
     */
    bool sameText(const std::string_view a, const std::string_view b)
    {
        return std::ranges::equal(a, b, [](const char x, const char y) {
            return lower(x) == lower(y);
        });
    }

    bool startsWith(const std::string_view text, const std::string_view prefix)
    {
        return !prefix.empty() && text.size() >= prefix.size() && sameText(text.substr(0, prefix.size()), prefix);
    }

    /**
     * Whether a model is an editor marker (markerx.nif, a helper-marker.nif), which draws nothing in the game: a mod's
     * data record, not an item.
     */
    bool isMarkerModel(const std::string_view path)
    {
        const auto file = path.substr(path.find_last_of("\\/") + 1);
        return std::ranges::search(file, std::string_view("marker"), [](const char a, const char b) {
            return lower(a) == b;
        }).begin() != file.end();
    }

    bool isMelee(const WeaponKind kind)
    {
        return kind >= WeaponKind::OneHandSword && kind <= WeaponKind::TwoHandAxe;
    }

    /**
     * Whether an item can be picked up and kept: named, not flagged non-playable where its record has the flag, with a
     * model that is not an editor marker where its record has one (Survival's effects, as Hungry, are aid records with a
     * name and none), armor with an armor addon to wear, not only for creatures and not a creature's body: a race's or
     * an NPC's skin made for a race other than the player's, as the Mirelurk King's, which has a name and no flag (an
     * NPC's skin can be a human outfit, as Army Fatigues, which stays; the race's Playable flag lets the hermit crab
     * hatchling's RadRoach skin through, so it is not used), not a weapon flagged as a mod's data record, and with a
     * name that has a letter or a digit after its sorting tag.
     */
    bool isPlayable(const ItemFacts& facts)
    {
        if (facts.name.empty() || facts.flaggedNotPlayable) {
            return false;
        }
        // a mod's data record, as Sim Settlements 2's building plans, skins and leader cards, is a weapon that cannot be
        // dropped, is not used in combat and is not hostile, which no weapon is together
        if (facts.type == ItemType::Weapon && facts.cantDrop && facts.notUsedInCombat && facts.nonHostile) {
            return false;
        }
        if (facts.type == ItemType::Armor && (!facts.hasArmorAddon || (facts.skin && !facts.forPlayerRace) || facts.creatureOnly)) {
            return false;
        }
        if (facts.model && (facts.model->empty() || isMarkerModel(*facts.model))) {
            return false;
        }
        return std::ranges::any_of(withoutTag(facts.name), [](const char c) {
            return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || static_cast<unsigned char>(c) >= 0x80;
        });
    }

    /**
     * The groups of the rules that are not keywords alone: a melee weapon and an explosive by its animation type (a
     * keyword misses mods' dummies), apparel as armor with no rating that is in no armor family, a medicine with the
     * chems, a magazine as a book that adds a perk, a component as the scrap item of a component record, and a data
     * item as a misc item with no keyword, no value and no weight (Sim Settlements 2's city plans, and quest items).
     */
    std::uint64_t groupsByRule(const ItemFacts& facts)
    {
        static const auto explosives = groupBit("weapons.explosives");
        static const auto melee = groupBit("weapons.melee");
        static const auto apparel = groupBit("armor.apparel");
        static const auto families = groupsOfType(ItemType::Armor) & ~apparel;
        static const auto chems = groupBit("aid.chems");
        static const auto magazines = groupBit("books.magazines");
        static const auto components = groupBit("misc.components");
        static const auto dataItems = groupBit(DATA_GROUP);

        switch (facts.type) {
        case ItemType::Weapon:
            if (facts.weaponKind == WeaponKind::Grenade || facts.weaponKind == WeaponKind::Mine) {
                return explosives;
            }
            return isMelee(facts.weaponKind) ? melee : 0;
        case ItemType::Armor:
            return (facts.keywordGroups & families) == 0 && facts.armorRating == 0 ? apparel : 0;
        case ItemType::Aid:
            return facts.medicine ? chems : 0;
        case ItemType::Book:
            return facts.addsPerkFlag && facts.teachesPerk ? magazines : 0;
        case ItemType::Misc: {
            const bool isData = facts.keywords == 0 && facts.value == 0 && std::fabs(facts.weight) < NO_WEIGHT;
            return (facts.scrapOfComponent ? components : 0) | (isData ? dataItems : 0);
        }
        default:
            return 0;
        }
    }

    /**
     * A weapon's traits: those of its keywords, and by its animation type the hands of a melee weapon and whether it is
     * a grenade or a mine, as the melee and explosives groups go by the type too. None for an item that is no weapon.
     */
    std::uint32_t weaponTraits(const ItemFacts& facts)
    {
        if (facts.type != ItemType::Weapon) {
            return 0;
        }
        auto traits = facts.keywordTraits;
        if (facts.weaponKind >= WeaponKind::OneHandSword && facts.weaponKind <= WeaponKind::OneHandMace) {
            traits |= weapon_traits::ONE_HANDED;
        } else if (facts.weaponKind == WeaponKind::TwoHandSword || facts.weaponKind == WeaponKind::TwoHandAxe) {
            traits |= weapon_traits::TWO_HANDED;
        } else if (facts.weaponKind == WeaponKind::Grenade) {
            traits |= weapon_traits::GRENADE;
        } else if (facts.weaponKind == WeaponKind::Mine) {
            traits |= weapon_traits::MINE;
        }
        return traits;
    }
}

namespace cheats_tools::items
{
    /**
     * The groups of the browser's Type list, in its order: the place of each is its bit in an item's groups.
     */
    const std::vector<ItemGroupDef>& itemGroups()
    {
        static const std::vector<ItemGroupDef> groups = [] {
            std::vector<ItemGroupDef> list;
            for (const auto& rule : groupRules()) {
                list.push_back({ .id = rule.id, .type = rule.type });
            }
            return list;
        }();
        return groups;
    }

    /**
     * The groups a keyword puts an item in, by its editor ID, whatever its case: none for a keyword of no group. The
     * scan asks it once for each keyword of the load order.
     */
    std::uint64_t groupsOfKeyword(const std::string_view editorId)
    {
        const auto& rules = groupRules();
        std::uint64_t bits = 0;
        for (std::size_t i = 0; i < rules.size(); ++i) {
            const auto matches = [&](const std::string_view id) {
                return sameText(editorId, id);
            };
            const auto starts = [&](const std::string_view prefix) {
                return startsWith(editorId, prefix);
            };
            if (std::ranges::any_of(rules[i].keywords, matches) || std::ranges::any_of(rules[i].prefixes, starts)) {
                bits |= 1ull << i;
            }
        }
        return bits;
    }

    /**
     * The weapon traits a keyword gives, by its editor ID: a pistol by its type or its pistol grip (the game's 10mm has
     * the type, a mod's pistol often the grip only), a shotgun, a rifle by any of the rifle types. Checked against the
     * game's weapons with devbench's items and its keywords.
     */
    std::uint32_t traitsOfKeyword(const std::string_view editorId)
    {
        static const std::array<std::pair<std::string_view, std::uint32_t>, 7> traitKeywords{ { { "WeaponTypePistol", weapon_traits::PISTOL },
            { "AnimsGripPistol", weapon_traits::PISTOL },
            { "WeaponTypeShotgun", weapon_traits::SHOTGUN },
            { "WeaponTypeRifle", weapon_traits::RIFLE },
            { "WeaponTypeAssaultRifle", weapon_traits::RIFLE },
            { "WeaponTypeSniper", weapon_traits::RIFLE },
            { "WeaponTypeGaussRifle", weapon_traits::RIFLE } } };
        std::uint32_t traits = 0;
        for (const auto& [id, bit] : traitKeywords) {
            if (sameText(editorId, id)) {
                traits |= bit;
            }
        }
        return traits;
    }

    /**
     * Whether a keyword is the one of armor only creatures wear, by its editor ID.
     */
    bool isCreatureOnlyKeyword(const std::string_view editorId)
    {
        return sameText(editorId, PLAYER_CANNOT_EQUIP);
    }

    /**
     * What a record is to the item browser, by its facts alone: none where it is no item the player can pick up and
     * keep (isPlayable), else its groups, those of its keywords and of the rules that are not keywords (groupsByRule),
     * only those of its own type; its weapon traits; and whether it is in the data group.
     */
    std::optional<ItemClass> classify(const ItemFacts& facts)
    {
        if (!isPlayable(facts)) {
            return std::nullopt;
        }
        static const auto dataItems = groupBit(DATA_GROUP);
        const auto groups = (facts.keywordGroups | groupsByRule(facts)) & groupsOfType(facts.type);
        return ItemClass{ .groups = groups, .traits = weaponTraits(facts), .data = (groups & dataItems) != 0 };
    }
}
