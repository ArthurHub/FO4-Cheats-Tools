#include "ModScan.h"

#include <chrono>
#include <numeric>
#include <unordered_map>
#include <unordered_set>

#include "areas/GameForms.h"
#include "core/perf/Perf.h"
#include "items/GameText.h"

using namespace cheats_tools::items;

namespace
{
    // a light plugin's forms start with FE, then its 12-bit index; runtime forms start with FF and have no plugin
    constexpr std::uint32_t LIGHT_PREFIX = 0xFE000000;
    constexpr std::uint32_t RUNTIME_PREFIX = 0xFF000000;

    // the block of a mod's data that holds its properties, as BGSMod::Container::GetData (the VR address library's
    // 659507) reads it; block 0 holds the mods it includes
    constexpr std::uint8_t PROPERTY_BLOCK = 1;

    /**
     * A typed keyword's form ID, by its index among the game's keywords of its type (BGSKeyword::GetTypedKeywordByIndex,
     * the typed keyword arrays at the VR address library's 1095775); 0 for an index out of range.
     */
    std::uint32_t typedKeyword(const RE::KeywordType type, const std::uint16_t index)
    {
        const auto keyword = RE::BGSKeyword::GetTypedKeywordByIndex(type, index);
        return keyword ? keyword->formID : 0;
    }

    /**
     * The form IDs of a typed keyword array's keywords, in its order, each once.
     */
    template <RE::KeywordType TYPE>
    std::vector<std::uint32_t> typedKeywords(const RE::BGSTypedKeywordValueArray<TYPE>& keywords)
    {
        std::vector<std::uint32_t> ids;
        for (std::uint32_t i = 0; keywords.array && i < keywords.size; ++i) {
            if (const auto id = typedKeyword(TYPE, keywords.array[i].keywordIndex); id != 0 && std::ranges::find(ids, id) == ids.end()) {
                ids.push_back(id);
            }
        }
        return ids;
    }

    /**
     * The kind of item a mod goes on, by its target form type: a weapon or an armor; none for another (an actor's,
     * Automatron's robot parts).
     */
    std::optional<ItemType> kindOf(const RE::BGSMod::Attachment::Mod& mod)
    {
        switch (mod.targetFormType.get()) {
        case RE::ENUM_FORM_ID::kWEAP:
            return ItemType::Weapon;
        case RE::ENUM_FORM_ID::kARMO:
            return ItemType::Armor;
        default:
            return std::nullopt;
        }
    }
}

namespace cheats_tools::areas::items
{
    /**
     * Game thread: the data handler's object mods, which the mod scan reads.
     */
    FormArrays modForms()
    {
        return FormArrays::copy({ RE::ENUM_FORM_ID::kOMOD });
    }

    /**
     * A worker: reads the load order's object mods of weapons and armor (modForms) into the mod index: each mod's attach point and the slots
     * it opens from its record, whether it has any property, its target keywords and its loose item from the game's maps
     * by mod, which keep them off the record (BGSMod::Attachment::GetAllModAssociations and GetAllLooseMods), and the
     * keywords they name with their editor IDs and the names the game gives them (a keyword's name is in the game's
     * sparse name map, TESFullName::GetFullName). Runtime forms are left out.
     */
    ModIndex scanMods(const FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            logger::warn("Mods: no data handler, no mods read");
            return {};
        }
        const auto start = std::chrono::steady_clock::now();
        const auto rankByName = pluginRanks(*dataHandler);
        const auto& looseMods = RE::BGSMod::Attachment::GetAllLooseMods();
        const auto& associations = RE::BGSMod::Attachment::GetAllModAssociations();

        struct PluginSlot
        {
            ItemPlugin plugin;
            std::size_t rank = 0;
        };

        std::unordered_map<std::uint32_t, std::size_t> slotByKey;
        std::vector<PluginSlot> slots;
        std::vector<ModEntry> entries;
        std::unordered_set<std::uint32_t> keywordIds;
        for (const auto mod : forms.of<RE::BGSMod::Attachment::Mod>()) {
            if (!mod || (mod->formID & 0xFF000000) == RUNTIME_PREFIX) {
                continue;
            }
            const auto kind = kindOf(*mod);
            const auto owner = mod->GetFile(0);
            if (!kind || !owner || owner->filename[0] == '\0') {
                continue;
            }
            const bool light = (mod->formID & 0xFF000000) == LIGHT_PREFIX;
            const auto key = light ? LIGHT_PREFIX | ((mod->formID & 0x00FFF000) >> 12) : mod->formID >> 24;
            auto [slot, inserted] = slotByKey.try_emplace(key, slots.size());
            if (inserted) {
                const auto name = gameTextToUtf8(owner->filename);
                const auto rank = rankByName.find(name);
                slots.push_back({ .plugin = { .name = name, .light = light, .index = static_cast<std::uint16_t>(key & 0xFFF) },
                    .rank = rank == rankByName.end() ? rankByName.size() + slots.size() : rank->second });
            }

            const auto loose = looseMods.find(mod);
            const auto association = associations.find(mod);
            ModEntry entry{ .formId = mod->formID,
                .plugin = slot->second,
                .kind = *kind,
                .name = gameTextToUtf8(RE::TESFullName::GetFullName(*mod, false)),
                .attachPoint = typedKeyword(RE::KeywordType::kAttachPoint, mod->attachPoint.keywordIndex),
                .attachParents = typedKeywords(mod->attachParents),
                .targetKeywords = association != associations.end() && association->second ? typedKeywords(*association->second) : std::vector<std::uint32_t>(),
                .looseItem = loose != looseMods.end() && loose->second ? loose->second->formID : 0,
                .inert = static_cast<const RE::BGSMod::Container&>(*mod).GetBuffer<RE::BGSMod::Property::Mod>(PROPERTY_BLOCK).empty() };
            keywordIds.insert(entry.attachPoint);
            keywordIds.insert(entry.attachParents.begin(), entry.attachParents.end());
            keywordIds.insert(entry.targetKeywords.begin(), entry.targetKeywords.end());
            entries.push_back(std::move(entry));
        }

        // the plugins in load order, and each mod's plugin by its new place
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

        std::vector<ModKeyword> keywords;
        for (const auto id : keywordIds) {
            if (const auto keyword = id != 0 ? RE::TESForm::GetFormByID<RE::BGSKeyword>(id) : nullptr) {
                keywords.push_back({ .formId = id, .editorId = keyword->formEditorID.c_str(), .name = gameTextToUtf8(RE::TESFullName::GetFullName(*keyword, false)) });
            }
        }

        const auto modCount = entries.size();
        ModIndex index(std::move(plugins), std::move(keywords), std::move(entries));
        const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        logger::info("Mods: read {} mods and {} keywords from {} plugins in {:.1f} ms", modCount, index.keywords().size(), index.plugins().size(), ms);
        return index;
    }

    /**
     * An item record's attach parent slots, in the record's order: a weapon's or an armor's; none for another form.
     */
    std::vector<std::uint32_t> recordSlots(const RE::TESForm& item)
    {
        switch (item.GetFormType()) {
        case RE::ENUM_FORM_ID::kWEAP:
            return typedKeywords(static_cast<const RE::TESObjectWEAP&>(item).attachParents);
        case RE::ENUM_FORM_ID::kARMO:
            return typedKeywords(static_cast<const RE::TESObjectARMO&>(item).attachParents);
        default:
            return {};
        }
    }

    /**
     * The form IDs of an item record's keywords, which a mod's target keywords are matched with.
     */
    std::vector<std::uint32_t> recordKeywords(const RE::TESForm& item)
    {
        const auto keywords = item.As<RE::BGSKeywordForm>();
        return keywords ? keywordsOf(*keywords) : std::vector<std::uint32_t>();
    }

    /**
     * The form IDs of the keywords of a keyword list, a record's or an instance's.
     */
    std::vector<std::uint32_t> keywordsOf(const RE::BGSKeywordForm& keywords)
    {
        std::vector<std::uint32_t> ids;
        keywords.ForEachKeyword([&](RE::BGSKeyword* keyword) {
            if (keyword) {
                ids.push_back(keyword->formID);
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
        return ids;
    }
}
