#include "StatsReader.h"

#include "areas/items/Inventory.h"
#include "debugviews/HitLog.h"

namespace
{
    using DamageTypes = RE::BSTArray<RE::BSTTuple<RE::TESForm*, RE::BGSTypedFormValuePair::SharedVal>>;

    /**
     * The id the panel's texts name a damage type by, as Developer » Damage's hits name it: from its editor ID.
     */
    std::string damageTypeId(const RE::TESForm& type)
    {
        const auto editorId = type.GetFormEditorID();
        return cheats_tools::debugviews::damageTypeId(editorId ? editorId : "");
    }

    /**
     * The name of a damage type's resistance, as the game names its actor value.
     */
    std::string resistanceName(const RE::TESForm& type)
    {
        const auto damageType = type.As<RE::BGSDamageType>();
        const auto resistance = damageType ? damageType->data.resistance : nullptr;
        return resistance ? cheats_tools::areas::items::itemName(*resistance) : std::string();
    }

    /**
     * Each damage type of a list, with its amount: a weapon's damage or an armor's resistance.
     */
    std::vector<cheats_tools::items::TypedAmount> typedAmounts(const DamageTypes* types)
    {
        std::vector<cheats_tools::items::TypedAmount> amounts;
        if (!types) {
            return amounts;
        }
        for (const auto& [type, value] : *types) {
            if (type && value.i > 0) {
                amounts.push_back({ .type = damageTypeId(*type), .amount = value.i });
            }
        }
        return amounts;
    }

    /**
     * The template an item comes with: the one its record marks default, else its first; null for an item with none.
     */
    const RE::BGSMod::Template::Item* defaultTemplate(const RE::TESBoundObject& object)
    {
        const auto& items = object.objectTemplate.items;
        for (const auto item : items) {
            if (item && item->isDefault) {
                return item;
            }
        }
        return items.empty() ? nullptr : items[0];
    }

    /**
     * The names of the mods an item's default template attaches, in its order, leaving out those with no name. A
     * template's first block holds them as BGSMod::Attachment::Instance (16 bytes, the mod's pointer first), not as
     * the ObjectIndexData of an instance's BGSObjectInstanceExtra.
     */
    std::vector<std::string> defaultModNames(const RE::TESBoundObject& object)
    {
        std::vector<std::string> names;
        const auto item = defaultTemplate(object);
        if (!item) {
            return names;
        }
        for (const auto& attachment : item->GetBuffer<RE::BGSMod::Attachment::Instance>(0)) {
            if (attachment.mod) {
                if (auto name = cheats_tools::areas::items::itemName(*attachment.mod); !name.empty()) {
                    names.push_back(std::move(name));
                }
            }
        }
        return names;
    }
}

namespace cheats_tools::areas::items
{
    /**
     * What the item browser's help line says of an item, from its record (weaponData, armorData, the value and weight
     * forms) and its default template, the mods it comes with by name; the numbers are the record's, before those mods.
     */
    cheats_tools::items::ItemStats readItemStats(const RE::TESForm& form)
    {
        cheats_tools::items::ItemStats stats;
        if (const auto weapon = form.As<RE::TESObjectWEAP>()) {
            const auto& data = weapon->weaponData;
            stats.damage = data.attackDamage;
            stats.damages = typedAmounts(data.damageTypes);
            stats.ammo = data.ammo ? itemName(*data.ammo) : std::string();
            stats.weight = data.weight;
            stats.value = static_cast<std::int32_t>(data.value);
        } else if (const auto armor = form.As<RE::TESObjectARMO>()) {
            const auto& data = armor->armorData;
            stats.armorRating = data.rating;
            stats.resistances = typedAmounts(data.damageTypes);
            stats.weight = data.weight;
            stats.value = static_cast<std::int32_t>(data.value);
        } else {
            if (const auto weight = form.As<RE::TESWeightForm>()) {
                stats.weight = weight->GetFormWeight();
            }
            if (const auto value = form.As<RE::TESValueForm>()) {
                stats.value = value->GetFormValue();
            }
        }
        if (const auto object = form.As<RE::TESBoundObject>(); object && (form.Is(RE::ENUM_FORM_ID::kWEAP) || form.Is(RE::ENUM_FORM_ID::kARMO))) {
            stats.mods = defaultModNames(*object);
        }
        return stats;
    }

    /**
     * Each damage type of a weapon's damage or an armor's resistances as the game has it, for devbench.
     */
    std::vector<DamageTypeFacts> damageTypeFacts(const RE::TESForm& form)
    {
        const DamageTypes* types = nullptr;
        if (const auto weapon = form.As<RE::TESObjectWEAP>()) {
            types = weapon->weaponData.damageTypes;
        } else if (const auto armor = form.As<RE::TESObjectARMO>()) {
            types = armor->armorData.damageTypes;
        }
        std::vector<DamageTypeFacts> facts;
        if (types) {
            for (const auto& [type, value] : *types) {
                if (type) {
                    facts.push_back({ .formId = type->GetFormID(), .resistance = resistanceName(*type), .id = damageTypeId(*type), .amount = value.i });
                }
            }
        }
        return facts;
    }
}
