#include "ItemScan.h"

#include <chrono>
#include <unordered_map>
#include <unordered_set>

#include "core/common/CommonUtils.h"
#include "core/perf/Perf.h"
#include "items/GameText.h"
#include "items/ItemParts.h"
#include "items/ItemRules.h"

using namespace cheats_tools::items;

namespace
{
    // a light plugin's forms start with FE, then its 12-bit index; runtime forms start with FF and have no plugin
    constexpr std::uint32_t LIGHT_PREFIX = 0xFE000000;
    constexpr std::uint32_t RUNTIME_PREFIX = 0xFF000000;

    // the non-playable flags: an armor's record flag, a weapon's data flag (WEAPON_FLAGS::kNotPlayable) and an ammo's
    // data flag, which RPS UI Framework's Spawner reads on VR too
    constexpr std::uint32_t ARMOR_NON_PLAYABLE = RE::TESObjectARMO::RecordFlags::kNonPlayable;
    constexpr auto AMMO_NON_PLAYABLE = std::to_underlying(RE::AMMO_DATA::Flag::kNonPlayable);

    // a book's data flag that it gives a perk as it is read: a magazine
    constexpr auto BOOK_ADDS_PERK = std::to_underlying(RE::OBJ_BOOK::Flag::kAddPerk);

    // an aid item's data flag that it is a medicine, as RadAway, which has no chem keyword
    constexpr auto AID_MEDICINE = std::to_underlying(RE::AlchemyItem::AlchemyFlag::kMedicine);

    // the player's base actor (Fallout4.esm "Player", NPC_ 0x7), whose race the player's apparel is made for
    constexpr std::uint32_t PLAYER_BASE = 0x7;

    // the rules' weapon kinds are the game's own values
    static_assert(std::to_underlying(WeaponKind::HandToHand) == std::to_underlying(RE::WEAPON_TYPE::kHandToHand));
    static_assert(std::to_underlying(WeaponKind::OneHandSword) == std::to_underlying(RE::WEAPON_TYPE::kOneHandSword));
    static_assert(std::to_underlying(WeaponKind::OneHandMace) == std::to_underlying(RE::WEAPON_TYPE::kOneHandMace));
    static_assert(std::to_underlying(WeaponKind::TwoHandSword) == std::to_underlying(RE::WEAPON_TYPE::kTwoHandSword));
    static_assert(std::to_underlying(WeaponKind::TwoHandAxe) == std::to_underlying(RE::WEAPON_TYPE::kTwoHandAxe));
    static_assert(std::to_underlying(WeaponKind::Gun) == std::to_underlying(RE::WEAPON_TYPE::kGun));
    static_assert(std::to_underlying(WeaponKind::Grenade) == std::to_underlying(RE::WEAPON_TYPE::kGrenade));
    static_assert(std::to_underlying(WeaponKind::Mine) == std::to_underlying(RE::WEAPON_TYPE::kMine));
    static_assert(std::to_underlying(WeaponKind::None) == std::to_underlying(RE::WEAPON_TYPE::kNone));

    /**
     * What a keyword gives the items that carry it, by the rules: the groups it puts them in and its weapon traits.
     */
    struct KeywordFacts
    {
        std::uint64_t groups = 0;
        std::uint32_t traits = 0;
    };

    /**
     * What the scan reads of the load order once, for every item's facts: what each keyword gives (those that give
     * nothing left out), the keyword of armor only creatures wear, the skins of the races and NPCs (their WNAM, only
     * compared, never read), the player's race, and the components' scrap items.
     */
    struct LoadOrderFacts
    {
        std::unordered_map<const RE::BGSKeyword*, KeywordFacts> keywords;
        const RE::BGSKeyword* creatureOnly = nullptr;
        std::unordered_set<const RE::TESForm*> skins;
        const RE::TESRace* playerRace = nullptr;
        std::unordered_set<const RE::TESForm*> scrapItems;
    };

    /**
     * Reads the load order's facts. Keywords keep their editor IDs in the game (BGSKeyword::formEditorID), which the
     * rules find a keyword's groups and traits by.
     */
    LoadOrderFacts loadOrderFacts(const cheats_tools::areas::FormArrays& forms)
    {
        LoadOrderFacts facts;
        for (const auto keyword : forms.of<RE::BGSKeyword>()) {
            if (!keyword) {
                continue;
            }
            const std::string_view editorId = keyword->formEditorID.c_str();
            if (const KeywordFacts gives{ .groups = groupsOfKeyword(editorId), .traits = traitsOfKeyword(editorId) }; gives.groups || gives.traits) {
                facts.keywords.emplace(keyword, gives);
            }
            if (!facts.creatureOnly && isCreatureOnlyKeyword(editorId)) {
                facts.creatureOnly = keyword;
            }
        }
        const auto playerBase = RE::TESForm::GetFormByID<RE::TESNPC>(PLAYER_BASE);
        facts.playerRace = playerBase ? playerBase->formRace : nullptr;
        for (const auto race : forms.of<RE::TESRace>()) {
            if (race && race->formSkin) {
                facts.skins.insert(race->formSkin);
            }
        }
        for (const auto npc : forms.of<RE::TESNPC>()) {
            if (npc && npc->formSkin) {
                facts.skins.insert(npc->formSkin);
            }
        }
        for (const auto component : forms.of<RE::BGSComponent>()) {
            if (component && component->scrapItem) {
                facts.scrapItems.insert(component->scrapItem);
            }
        }
        return facts;
    }

    /**
     * An item record's facts, as the rules take them (items/ItemRules.h): read from the record, with no rule applied
     * here.
     */
    ItemFacts factsOf(const RE::TESForm& form, const ItemType type, const std::string_view name, const LoadOrderFacts& loadOrder)
    {
        ItemFacts facts{ .type = type, .name = name, .flaggedNotPlayable = cheats_tools::areas::items::flaggedNotPlayable(form) };
        if (const auto keywords = form.As<RE::BGSKeywordForm>()) {
            facts.keywords = keywords->GetNumKeywords();
            keywords->ForEachKeyword([&](RE::BGSKeyword* keyword) {
                if (const auto it = loadOrder.keywords.find(keyword); it != loadOrder.keywords.end()) {
                    facts.keywordGroups |= it->second.groups;
                    facts.keywordTraits |= it->second.traits;
                }
                facts.creatureOnly = facts.creatureOnly || (keyword && keyword == loadOrder.creatureOnly);
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        if (const auto model = form.As<RE::TESModel>()) {
            const auto path = model->GetModel();
            facts.model = path ? std::string_view(path) : std::string_view();
        }
        switch (form.GetFormType()) {
        case RE::ENUM_FORM_ID::kWEAP: {
            using enum RE::WEAPON_FLAGS;
            const auto& data = static_cast<const RE::TESObjectWEAP&>(form).weaponData;
            facts.weaponKind = static_cast<WeaponKind>(std::to_underlying(data.type.get()));
            facts.cantDrop = data.flags.any(kCantDrop);
            facts.notUsedInCombat = data.flags.any(kNotUsedInNormalCombat);
            facts.nonHostile = data.flags.any(kNonHostile);
            break;
        }
        case RE::ENUM_FORM_ID::kARMO: {
            const auto& armor = static_cast<const RE::TESObjectARMO&>(form);
            facts.armorRating = armor.armorData.rating;
            facts.hasArmorAddon = !armor.modelArray.empty();
            facts.skin = loadOrder.skins.contains(&form);
            facts.forPlayerRace = armor.formRace == loadOrder.playerRace;
            break;
        }
        case RE::ENUM_FORM_ID::kALCH:
            facts.medicine = (static_cast<const RE::AlchemyItem&>(form).data.flags & AID_MEDICINE) != 0;
            break;
        case RE::ENUM_FORM_ID::kBOOK: {
            const auto& data = static_cast<const RE::TESObjectBOOK&>(form).data;
            facts.addsPerkFlag = (data.flags & BOOK_ADDS_PERK) != 0;
            facts.teachesPerk = data.teaches.perk != nullptr;
            break;
        }
        case RE::ENUM_FORM_ID::kMISC: {
            const auto& misc = static_cast<const RE::TESObjectMISC&>(form);
            facts.scrapOfComponent = loadOrder.scrapItems.contains(&form);
            facts.value = misc.GetFormValue();
            facts.weight = misc.GetFormWeight();
            break;
        }
        default:
            break;
        }
        return facts;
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
    std::unordered_set<const RE::TESForm*> obtainableItems(const cheats_tools::areas::FormArrays& forms)
    {
        std::unordered_set<const RE::TESForm*> reachable;
        std::unordered_set<const RE::TESForm*> visited;
        for (const auto list : forms.of<RE::TESLevItem>()) {
            addReachable(list, reachable, visited);
        }
        for (const auto container : forms.of<RE::TESObjectCONT>()) {
            if (container) {
                addContainerItems(*container, reachable, visited);
            }
        }
        for (const auto npc : forms.of<RE::TESNPC>()) {
            if (npc) {
                addContainerItems(*npc, reachable, visited);
            }
        }
        for (const auto recipe : forms.of<RE::BGSConstructibleObject>()) {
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
     * Game thread: the data handler's form arrays the item scan reads, the item types' and those it reads facts from.
     */
    FormArrays itemForms()
    {
        using enum RE::ENUM_FORM_ID;
        return FormArrays::copy({ kWEAP, kARMO, kAMMO, kALCH, kBOOK, kNOTE, kMISC, kKEYM, kLVLI, kCONT, kNPC_, kCOBJ, kKYWD, kRACE, kCMPO });
    }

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

    /**
     * A worker: reads every item of the load order into an index, as RPS UI Framework's Spawner does on VR: the item
     * types' forms copied by itemForms(), leaving out forms with no file and those the rules do not take as an item
     * (items/ItemRules.h), which each record's facts are read for. A form's plugin is its form ID's (the high byte, or
     * FE and the light plugin's index), named by the file that defines it and ranked by the data handler's own file
     * list, as FO4-CommonLib's compiled collection does not read Daytripper's.
     */
    ItemIndex scanItems(const FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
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

        const auto loadOrder = loadOrderFacts(forms);
        const auto obtainable = obtainableItems(forms);

        struct PluginSlot
        {
            ItemPlugin plugin;
            std::size_t rank = 0;
        };

        std::unordered_map<std::uint32_t, std::size_t> slotByKey;
        std::vector<PluginSlot> slots;
        std::vector<ItemEntry> entries;
        std::size_t unranked = 0;
        for (const auto& scanned : SCANNED_TYPES) {
            for (const auto form : forms.of(scanned.formType)) {
                if (!form || (form->formID & 0xFF000000) == RUNTIME_PREFIX) {
                    continue;
                }
                const auto name = RE::TESFullName::GetFullName(*form, false);
                const auto owner = form->GetFile(0);
                if (!owner || owner->filename[0] == '\0') {
                    continue;
                }
                const auto item = classify(factsOf(*form, scanned.type, name, loadOrder));
                if (!item) {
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

                entries.push_back({ .formId = form->formID,
                    .plugin = slot->second,
                    .type = scanned.type,
                    .groups = item->groups,
                    .name = gameTextToUtf8(name),
                    .data = item->data,
                    .slots = slotMask(*form),
                    .traits = item->traits,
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

        auto groups = itemGroups();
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
