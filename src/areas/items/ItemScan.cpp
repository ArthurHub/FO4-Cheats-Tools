#include "ItemScan.h"

#include <chrono>
#include <unordered_map>
#include <unordered_set>

#include "core/common/CommonUtils.h"
#include "items/GameText.h"
#include "items/ItemParts.h"

using namespace cheats_tools::items;

namespace
{
    // a light plugin's forms start with FE, then its 12-bit index; runtime forms start with FF and have no plugin
    constexpr std::uint32_t LIGHT_PREFIX = 0xFE000000;
    constexpr std::uint32_t RUNTIME_PREFIX = 0xFF000000;

    // the non-playable flags (xEdit's record definitions): an armor's record flag, a weapon's data flag (CommonLibF4's
    // WEAPON_FLAGS::kNotPlayable) and an ammo's data flag, which RPS UI Framework's Spawner reads on VR too
    constexpr std::uint32_t ARMOR_NON_PLAYABLE = 0x4;
    constexpr std::int8_t AMMO_NON_PLAYABLE = 0x2;

    // a book's data flag that it gives a perk as it is read (xEdit: BOOK DNAM "Add Perk"): a magazine
    constexpr std::int8_t BOOK_ADDS_PERK = 0x10;

    // an aid item's data flag that it is a medicine (xEdit: ALCH ENIT "Medicine"), as RadAway, which has no chem keyword
    constexpr std::uint32_t AID_MEDICINE = 0x10000;

    // the player's base actor (Fallout4.esm "Player", NPC_ 0x7), whose race the player's apparel is made for
    constexpr std::uint32_t PLAYER_BASE = 0x7;

    // the keyword of armor only creatures wear, as a super mutant's harness
    constexpr std::string_view PLAYER_CANNOT_EQUIP = "playerCannotEquip";

    // the group of misc items that are mods' data records and quest items, which the config hides
    constexpr auto DATA_GROUP = "misc.data";

    /**
     * Whether a model is an editor marker (markerx.nif, a helper-marker.nif), which draws nothing in the game: a mod's
     * data record, not an item.
     */
    bool isMarkerModel(const std::string_view path)
    {
        const auto file = path.substr(path.find_last_of("\\/") + 1);
        return std::ranges::search(file, std::string_view("marker"), [](const char a, const char b) {
            return std::tolower(static_cast<unsigned char>(a)) == b;
        }).begin() != file.end();
    }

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

    bool sameText(const std::string_view a, const std::string_view b)
    {
        return a.size() == b.size() && _strnicmp(a.data(), b.data(), a.size()) == 0;
    }

    bool startsWith(const std::string_view text, const std::string_view prefix)
    {
        return !prefix.empty() && text.size() >= prefix.size() && sameText(text.substr(0, prefix.size()), prefix);
    }

    /**
     * The groups each keyword of the load order puts an item in, by the rules' editor IDs. Keywords keep their editor IDs
     * in the game (BGSKeyword::formEditorID).
     */
    std::unordered_map<const RE::BGSKeyword*, std::uint64_t> keywordGroups(RE::TESDataHandler& dataHandler)
    {
        std::unordered_map<const RE::BGSKeyword*, std::uint64_t> groups;
        const auto& rules = groupRules();
        for (const auto keyword : dataHandler.GetFormArray<RE::BGSKeyword>()) {
            if (!keyword) {
                continue;
            }
            const std::string_view editorId = keyword->formEditorID.c_str();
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
            if (bits) {
                groups.emplace(keyword, bits);
            }
        }
        return groups;
    }

    /**
     * The groups of the rules that are not keywords alone: a melee weapon and an explosive by its animation type (a
     * keyword misses mods' dummies), apparel as armor with no rating that is in no armor family, a medicine with the
     * chems, a magazine as a book that adds a perk, a component as the scrap item of a component record, and a data
     * item as a misc item with no keyword, no value and no weight (Sim Settlements 2's city plans, and quest items).
     */
    std::uint64_t groupsByRule(const RE::TESForm& form, const std::uint64_t byKeyword, const std::unordered_set<const RE::TESForm*>& scrapItems)
    {
        static const auto explosives = groupBit("weapons.explosives");
        static const auto melee = groupBit("weapons.melee");
        static const auto apparel = groupBit("armor.apparel");
        static const auto families = groupsOfType(ItemType::Armor) & ~apparel;
        static const auto chems = groupBit("aid.chems");
        static const auto magazines = groupBit("books.magazines");
        static const auto components = groupBit("misc.components");
        static const auto dataItems = groupBit(DATA_GROUP);

        using WeaponType = RE::WEAPON_TYPE;
        switch (form.GetFormType()) {
        case RE::ENUM_FORM_ID::kWEAP: {
            const auto type = static_cast<const RE::TESObjectWEAP&>(form).weaponData.type.get();
            if (type == WeaponType::kGrenade || type == WeaponType::kMine) {
                return explosives;
            }
            return type >= WeaponType::kOneHandSword && type <= WeaponType::kTwoHandAxe ? melee : 0;
        }
        case RE::ENUM_FORM_ID::kARMO:
            return (byKeyword & families) == 0 && static_cast<const RE::TESObjectARMO&>(form).armorData.rating == 0 ? apparel : 0;
        case RE::ENUM_FORM_ID::kALCH:
            return (static_cast<const RE::AlchemyItem&>(form).data.flags & AID_MEDICINE) != 0 ? chems : 0;
        case RE::ENUM_FORM_ID::kBOOK: {
            const auto& data = static_cast<const RE::TESObjectBOOK&>(form).data;
            return (data.flags & BOOK_ADDS_PERK) != 0 && data.teaches.perk ? magazines : 0;
        }
        case RE::ENUM_FORM_ID::kMISC: {
            const auto keywords = form.As<RE::BGSKeywordForm>();
            const auto value = form.As<RE::TESValueForm>();
            const auto weight = form.As<RE::TESWeightForm>();
            const bool isData = (!keywords || keywords->GetNumKeywords() == 0) && value && value->GetFormValue() == 0 && weight && common::fEqual(weight->GetFormWeight(), 0.0f);
            return (scrapItems.contains(&form) ? components : 0) | (isData ? dataItems : 0);
        }
        default:
            return 0;
        }
    }

    /**
     * Whether an item can be picked up and kept: not flagged non-playable where its record has the flag, with a model
     * that is not an editor marker where its record has one (Survival's effects, as Hungry, are aid records with a name
     * and none; armor has its models per body, not this one), armor with an armor addon to wear, not only for
     * creatures and not a creature's body: a race's or an NPC's skin made for a race other than the player's, as the
     * Mirelurk King's, which has a name and no flag (an NPC's skin can be a human outfit, as Army Fatigues, which stays;
     * the race's Playable flag lets the hermit crab hatchling's RadRoach skin through, so it is not used), not a weapon
     * flagged as a mod's data record, and with a name that has a letter or a digit after its sorting tag.
     */
    bool isPlayable(const RE::TESForm& form, const std::string_view name, const RE::BGSKeyword* playerCannotEquip, const std::unordered_set<const RE::TESForm*>& skins,
        const RE::TESRace* playerRace)
    {
        if (cheats_tools::areas::items::flaggedNotPlayable(form)) {
            return false;
        }
        switch (form.GetFormType()) {
        case RE::ENUM_FORM_ID::kWEAP: {
            // a mod's data record, as Sim Settlements 2's building plans, skins and leader cards, is a weapon that cannot
            // be dropped, is not used in combat and is not hostile, which no weapon is together
            using enum RE::WEAPON_FLAGS;
            if (static_cast<const RE::TESObjectWEAP&>(form).weaponData.flags.all(kCantDrop, kNotUsedInNormalCombat, kNonHostile)) {
                return false;
            }
            break;
        }
        case RE::ENUM_FORM_ID::kARMO:
            if (static_cast<const RE::TESObjectARMO&>(form).modelArray.empty()) {
                return false;
            }
            if (const auto race = static_cast<const RE::TESObjectARMO&>(form).formRace; skins.contains(&form) && race != playerRace) {
                return false;
            }
            if (const auto keywords = form.As<RE::BGSKeywordForm>(); playerCannotEquip && keywords && keywords->HasKeyword(playerCannotEquip)) {
                return false;
            }
            break;
        default:
            break;
        }
        if (const auto model = form.As<RE::TESModel>(); model && (!model->GetModel() || model->GetModel()[0] == '\0' || isMarkerModel(model->GetModel()))) {
            return false;
        }
        return std::ranges::any_of(withoutTag(name), [](const char c) {
            return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || static_cast<unsigned char>(c) >= 0x80;
        });
    }

    /**
     * The weapon traits each keyword of the load order gives, by its editor ID: a pistol by its type or its pistol grip
     * (the game's 10mm has the type, a mod's pistol often the grip only), a shotgun, a rifle by any of the rifle types.
     * Checked against the game's weapons with devbench's items and its keywords.
     */
    std::unordered_map<const RE::BGSKeyword*, std::uint32_t> keywordTraits(RE::TESDataHandler& dataHandler)
    {
        using namespace cheats_tools::items;
        static const std::array<std::pair<std::string_view, std::uint32_t>, 7> traitKeywords{ { { "WeaponTypePistol", weapon_traits::PISTOL },
            { "AnimsGripPistol", weapon_traits::PISTOL },
            { "WeaponTypeShotgun", weapon_traits::SHOTGUN },
            { "WeaponTypeRifle", weapon_traits::RIFLE },
            { "WeaponTypeAssaultRifle", weapon_traits::RIFLE },
            { "WeaponTypeSniper", weapon_traits::RIFLE },
            { "WeaponTypeGaussRifle", weapon_traits::RIFLE } } };
        std::unordered_map<const RE::BGSKeyword*, std::uint32_t> traits;
        for (const auto keyword : dataHandler.GetFormArray<RE::BGSKeyword>()) {
            if (!keyword) {
                continue;
            }
            const std::string_view editorId = keyword->formEditorID.c_str();
            for (const auto& [id, bit] : traitKeywords) {
                if (sameText(editorId, id)) {
                    traits[keyword] |= bit;
                }
            }
        }
        return traits;
    }

    /**
     * A weapon's traits: those of its keywords, and by its weapon type the hands of a melee weapon and whether it is a
     * grenade or a mine, as the melee and explosives groups go by the type too. None for a form that is not a weapon.
     */
    std::uint32_t weaponTraits(const RE::TESForm& form, const std::unordered_map<const RE::BGSKeyword*, std::uint32_t>& byKeyword)
    {
        using namespace cheats_tools::items;
        if (form.GetFormType() != RE::ENUM_FORM_ID::kWEAP) {
            return 0;
        }
        std::uint32_t traits = 0;
        if (const auto keywords = form.As<RE::BGSKeywordForm>()) {
            keywords->ForEachKeyword([&](RE::BGSKeyword* keyword) {
                if (const auto it = byKeyword.find(keyword); it != byKeyword.end()) {
                    traits |= it->second;
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        using WeaponType = RE::WEAPON_TYPE;
        const auto type = static_cast<const RE::TESObjectWEAP&>(form).weaponData.type.get();
        if (type >= WeaponType::kOneHandSword && type <= WeaponType::kOneHandMace) {
            traits |= weapon_traits::ONE_HANDED;
        } else if (type == WeaponType::kTwoHandSword || type == WeaponType::kTwoHandAxe) {
            traits |= weapon_traits::TWO_HANDED;
        } else if (type == WeaponType::kGrenade) {
            traits |= weapon_traits::GRENADE;
        } else if (type == WeaponType::kMine) {
            traits |= weapon_traits::MINE;
        }
        return traits;
    }

    /**
     * Adds the forms a leveled list can give, following the lists in it, each list once.
     */
    void addReachable(const RE::TESForm* form, std::unordered_set<const RE::TESForm*>& reachable, std::unordered_set<const RE::TESForm*>& visited)
    {
        if (!form) {
            return;
        }
        if (!form->Is(RE::ENUM_FORM_ID::kLVLI)) {
            reachable.insert(form);
            return;
        }
        if (!visited.insert(form).second) {
            return;
        }
        const auto list = static_cast<const RE::TESLevItem*>(form);
        if (list->leveledLists) {
            for (std::int32_t i = 0; i < list->baseListCount; ++i) {
                addReachable(list->leveledLists[i].form, reachable, visited);
            }
        }
    }

    /**
     * Adds the items of a container's or an NPC's own inventory, a leveled list among them followed through.
     */
    void addContainerItems(const RE::TESContainer& container, std::unordered_set<const RE::TESForm*>& reachable, std::unordered_set<const RE::TESForm*>& visited)
    {
        container.ForEachContainerObject([&](RE::ContainerObject& entry) {
            addReachable(entry.obj, reachable, visited);
            return true;
        });
    }

    /**
     * The items the player can get in normal play: those a leveled list gives (loot, vendors), those in a container's
     * or an NPC's own inventory (a unique on its owner, a key in a safe), and those a recipe makes; a leveled list among
     * them is followed through the lists in it. An item placed in the world or given by a quest script is in none.
     * Containers and NPCs are read through TESContainer's array, which Robco Patcher VR edits on VR through
     * FO4-CommonLib (Modding-Reference: F4VR/Analysis/gold/Robco-Patcher-VR_RE_REFERENCE.md).
     */
    std::unordered_set<const RE::TESForm*> obtainableItems(RE::TESDataHandler& dataHandler)
    {
        std::unordered_set<const RE::TESForm*> reachable;
        std::unordered_set<const RE::TESForm*> visited;
        for (const auto list : dataHandler.GetFormArray<RE::TESLevItem>()) {
            addReachable(list, reachable, visited);
        }
        for (const auto container : dataHandler.GetFormArray<RE::TESObjectCONT>()) {
            if (container) {
                addContainerItems(*container, reachable, visited);
            }
        }
        for (const auto npc : dataHandler.GetFormArray<RE::TESNPC>()) {
            if (npc) {
                addContainerItems(*npc, reachable, visited);
            }
        }
        for (const auto recipe : dataHandler.GetFormArray<RE::BGSConstructibleObject>()) {
            if (recipe) {
                addReachable(recipe->GetCreatedItem(), reachable, visited);
            }
        }
        return reachable;
    }

    /**
     * An armor's biped slot mask (bit 0 is slot 30); 0 for a form that is not an armor.
     */
    std::uint32_t slotMask(const RE::TESForm& form)
    {
        if (form.GetFormType() != RE::ENUM_FORM_ID::kARMO) {
            return 0;
        }
        // TESBipedModelForm has a GetFilledSlots too: the slots are BGSBipedObjectForm's
        return static_cast<const RE::BGSBipedObjectForm&>(static_cast<const RE::TESObjectARMO&>(form)).GetFilledSlots();
    }

    struct ScannedType
    {
        RE::ENUM_FORM_ID formType;
        ItemType type;
    };

    constexpr std::array SCANNED_TYPES{ ScannedType{ RE::ENUM_FORM_ID::kWEAP, ItemType::Weapon },
        ScannedType{ RE::ENUM_FORM_ID::kARMO, ItemType::Armor },
        ScannedType{ RE::ENUM_FORM_ID::kAMMO, ItemType::Ammo },
        ScannedType{ RE::ENUM_FORM_ID::kALCH, ItemType::Aid },
        ScannedType{ RE::ENUM_FORM_ID::kBOOK, ItemType::Book },
        ScannedType{ RE::ENUM_FORM_ID::kNOTE, ItemType::Book },
        ScannedType{ RE::ENUM_FORM_ID::kMISC, ItemType::Misc },
        ScannedType{ RE::ENUM_FORM_ID::kKEYM, ItemType::Key } };
}

namespace cheats_tools::areas::items
{
    /**
     * Reads every item of the load order into an index, on the game thread, once the game's data is loaded, as RPS UI
     * Framework's Spawner does on VR: the data handler's form arrays of the item types, leaving out runtime forms, forms
     * with no name or no file, and non-playable ones. A form's plugin is its form ID's (the high byte, or FE and the
     * light plugin's index), named by the file that defines it and ranked by the data handler's own file list, as
     * FO4-CommonLib's compiled collection does not read Daytripper's.
     */
    /**
     * Whether a form's record flags it non-playable: an armor's record flag, a weapon's data flag or an ammo's data flag.
     * Forms of other types have no such flag.
     */
    bool flaggedNotPlayable(const RE::TESForm& form)
    {
        switch (form.GetFormType()) {
        case RE::ENUM_FORM_ID::kWEAP:
            return static_cast<const RE::TESObjectWEAP&>(form).weaponData.flags.any(RE::WEAPON_FLAGS::kNotPlayable);
        case RE::ENUM_FORM_ID::kARMO:
            return (form.formFlags & ARMOR_NON_PLAYABLE) != 0;
        case RE::ENUM_FORM_ID::kAMMO:
            return (static_cast<const RE::TESAmmo&>(form).data.flags & AMMO_NON_PLAYABLE) != 0;
        default:
            return false;
        }
    }

    ItemIndex scanItems()
    {
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            logger::warn("Items: no data handler, no items read");
            return {};
        }
        const auto start = std::chrono::steady_clock::now();

        // the load order by file name, the active file last
        std::unordered_map<std::string, std::size_t> rankByName;
        for (const auto file : dataHandler->files) {
            if (file && file != dataHandler->activeFile && file->filename[0] != '\0') {
                rankByName.try_emplace(file->filename, rankByName.size());
            }
        }
        if (const auto active = dataHandler->activeFile; active && active->filename[0] != '\0') {
            rankByName.insert_or_assign(active->filename, rankByName.size());
        }

        const auto byKeyword = keywordGroups(*dataHandler);
        const auto byKeywordTraits = keywordTraits(*dataHandler);
        const auto obtainable = obtainableItems(*dataHandler);
        const RE::BGSKeyword* playerCannotEquip = nullptr;
        for (const auto keyword : dataHandler->GetFormArray<RE::BGSKeyword>()) {
            if (keyword && sameText(keyword->formEditorID.c_str(), PLAYER_CANNOT_EQUIP)) {
                playerCannotEquip = keyword;
                break;
            }
        }
        // the skins of the races and NPCs (their WNAM), only compared, never read
        const auto playerBase = RE::TESForm::GetFormByID<RE::TESNPC>(PLAYER_BASE);
        const RE::TESRace* playerRace = playerBase ? playerBase->formRace : nullptr;
        std::unordered_set<const RE::TESForm*> skins;
        for (const auto race : dataHandler->GetFormArray<RE::TESRace>()) {
            if (race && race->formSkin) {
                skins.insert(race->formSkin);
            }
        }
        for (const auto npc : dataHandler->GetFormArray<RE::TESNPC>()) {
            if (npc && npc->formSkin) {
                skins.insert(npc->formSkin);
            }
        }
        std::unordered_set<const RE::TESForm*> scrapItems;
        for (const auto component : dataHandler->GetFormArray<RE::BGSComponent>()) {
            if (component && component->scrapItem) {
                scrapItems.insert(component->scrapItem);
            }
        }

        struct PluginSlot
        {
            ItemPlugin plugin;
            std::size_t rank = 0;
        };

        const auto dataBit = groupBit(DATA_GROUP);
        std::unordered_map<std::uint32_t, std::size_t> slotByKey;
        std::vector<PluginSlot> slots;
        std::vector<ItemEntry> entries;
        std::size_t unranked = 0;
        for (const auto& scanned : SCANNED_TYPES) {
            for (const auto form : dataHandler->formArrays[std::to_underlying(scanned.formType)]) {
                if (!form || (form->formID & 0xFF000000) == RUNTIME_PREFIX) {
                    continue;
                }
                const auto name = RE::TESFullName::GetFullName(*form, false);
                const auto owner = form->GetFile(0);
                if (name.empty() || !owner || owner->filename[0] == '\0' || !isPlayable(*form, name, playerCannotEquip, skins, playerRace)) {
                    continue;
                }
                const bool light = (form->formID & 0xFF000000) == LIGHT_PREFIX;
                const auto key = light ? LIGHT_PREFIX | ((form->formID & 0x00FFF000) >> 12) : form->formID >> 24;
                auto [slot, inserted] = slotByKey.try_emplace(key, slots.size());
                if (inserted) {
                    const auto rank = rankByName.find(owner->filename);
                    if (rank == rankByName.end()) {
                        ++unranked;
                    }
                    slots.push_back({ .plugin = { .name = gameTextToUtf8(owner->filename), .light = light, .index = static_cast<std::uint16_t>(key & 0xFFF) },
                        .rank = rank == rankByName.end() ? rankByName.size() + slots.size() : rank->second });
                }

                std::uint64_t groups = 0;
                if (const auto keywords = form->As<RE::BGSKeywordForm>()) {
                    keywords->ForEachKeyword([&](RE::BGSKeyword* keyword) {
                        if (const auto it = byKeyword.find(keyword); it != byKeyword.end()) {
                            groups |= it->second;
                        }
                        return RE::BSContainer::ForEachResult::kContinue;
                    });
                }
                groups |= groupsByRule(*form, groups, scrapItems);
                groups &= groupsOfType(scanned.type);
                entries.push_back({ .formId = form->formID,
                    .plugin = slot->second,
                    .type = scanned.type,
                    .groups = groups,
                    .name = gameTextToUtf8(name),
                    .data = (groups & dataBit) != 0,
                    .slots = slotMask(*form),
                    .traits = weaponTraits(*form, byKeywordTraits),
                    .unobtainable = !obtainable.contains(form) });
            }
        }

        // the plugins in load order, and each item's plugin by its new place
        std::vector<std::size_t> order(slots.size());
        std::iota(order.begin(), order.end(), std::size_t{ 0 });
        std::ranges::sort(order, {}, [&](const std::size_t slot) {
            return slots[slot].rank;
        });
        std::vector<std::size_t> placeOfSlot(slots.size());
        std::vector<ItemPlugin> plugins;
        for (const auto slot : order) {
            placeOfSlot[slot] = plugins.size();
            plugins.push_back(std::move(slots[slot].plugin));
        }
        for (auto& entry : entries) {
            entry.plugin = placeOfSlot[entry.plugin];
        }

        std::vector<ItemGroupDef> groups;
        for (const auto& rule : groupRules()) {
            groups.push_back({ .id = rule.id, .type = rule.type });
        }
        const auto itemCount = entries.size();
        ItemIndex index(std::move(plugins), std::move(groups), std::move(entries));
        const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        logger::info("Items: read {} items from {} plugins in {:.1f} ms", itemCount, index.plugins().size(), ms);
        for (const auto& plugin : index.plugins()) {
            if (plugin.light) {
                logger::info("Items: light plugin {} at FE {:03X}", plugin.name, plugin.index);
            }
        }
        if (unranked > 0) {
            logger::warn("Items: {} plugins were not in the data handler's file list, listed last", unranked);
        }
        return index;
    }

    /**
     * The editor IDs of a form's keywords, for devbench to check the groups' keywords in the game.
     */
    std::vector<std::string> keywordIds(const RE::TESForm& form)
    {
        std::vector<std::string> ids;
        if (const auto keywords = form.As<RE::BGSKeywordForm>()) {
            keywords->ForEachKeyword([&](RE::BGSKeyword* keyword) {
                ids.emplace_back(keyword->formEditorID.c_str());
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        return ids;
    }

    /**
     * An armor's biped slots as the Creation Kit numbers them (the slot mask's bit 0 is slot 30), for devbench to check
     * the apparel subgroups in the game; none for a form that is not an armor.
     */
    std::vector<int> bipedSlots(const RE::TESForm& form)
    {
        std::vector<int> slots;
        const auto mask = slotMask(form);
        for (int bit = 0; bit < 32; ++bit) {
            if ((mask >> bit & 1) != 0) {
                slots.push_back(30 + bit);
            }
        }
        return slots;
    }

    /**
     * The name and form ID of the race an armor is made for, for devbench to check the creature skins in the game;
     * empty for a form that is not an armor or an armor with no race.
     */
    std::string armorRace(const RE::TESForm& form)
    {
        if (form.GetFormType() != RE::ENUM_FORM_ID::kARMO) {
            return {};
        }
        const auto race = static_cast<const RE::TESObjectARMO&>(form).formRace;
        return race ? std::format("{} 0x{:08X}", gameTextToUtf8(RE::TESFullName::GetFullName(*race, false)), race->formID) : std::string();
    }
}
