#include "StatsReader.h"

#include "areas/items/Inventory.h"
#include "core/game/DamageTypes.h"
#include "core/game/ItemFacts.h"
#include "debugviews/HitLog.h"

namespace
{
    using DamageTypes = RE::BSTArray<RE::BSTTuple<RE::TESForm*, RE::BGSTypedFormValuePair::SharedVal>>;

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
     * The damage types of a list by kind, each kind's amounts summed: a weapon's damage (the weapon given, so the
     * Cryolator's is cryo) or an armor's resistance. A type of the physical kind, as a mod's own can be, adds to
     * `physical`, the weapon's damage or the armor's rating.
     */
    std::vector<cheats_tools::items::TypedAmount> typedAmounts(const DamageTypes* types, const RE::TESForm* weapon, std::uint32_t& physical)
    {
        std::vector<cheats_tools::items::TypedAmount> amounts;
        if (!types) {
            return amounts;
        }
        for (const auto& [type, value] : *types) {
            if (!type || value.i == 0) {
                continue;
            }
            auto kind = cheats_tools::areas::items::damageKindOf(*type, weapon);
            if (kind == f4cf::game::damageKindId(f4cf::game::DamageKind::Physical)) {
                physical += value.i;
            } else if (const auto found = std::ranges::find(amounts, kind, &cheats_tools::items::TypedAmount::type); found != amounts.end()) {
                found->amount += value.i;
            } else {
                amounts.push_back({ .type = std::move(kind), .amount = value.i });
            }
        }
        return amounts;
    }

    /**
     * The names of the mods an item comes with, in their order, leaving out those with no name.
     */
    std::vector<std::string> defaultModNames(const RE::TESBoundObject& object)
    {
        std::vector<std::string> names;
        for (const auto mod : f4cf::game::getDefaultMods(object)) {
            if (auto name = cheats_tools::areas::items::itemName(*mod); !name.empty()) {
                names.push_back(std::move(name));
            }
        }
        return names;
    }
}

namespace cheats_tools::areas::items
{
    /**
     * The id the panel's texts name a damage type by (`damageType.<id>`), Developer » Damage's hits and the item stats
     * alike: its kind (the framework's damageKindId, "cryo" for the Cryolator's with the weapon given), else, for a type of
     * no kind, an id from its editor ID.
     */
    std::string damageKindOf(const RE::TESForm& type, const RE::TESForm* weapon)
    {
        if (const auto kind = f4cf::game::getDamageKind(type, weapon)) {
            return std::string(f4cf::game::damageKindId(*kind));
        }
        const auto editorId = type.GetFormEditorID();
        return cheats_tools::debugviews::damageTypeId(editorId ? editorId : "");
    }

    /**
     * What the item browser's help line says of an item, from its record (weaponData, armorData, the value and weight
     * forms) and its default template, the mods it comes with by name; the numbers are the record's, before those mods.
     */
    cheats_tools::items::ItemStats readItemStats(const RE::TESForm& form)
    {
        cheats_tools::items::ItemStats stats;
        if (const auto weapon = form.As<RE::TESObjectWEAP>()) {
            const auto& data = weapon->weaponData;
            std::uint32_t damage = data.attackDamage;
            stats.damages = typedAmounts(data.damageTypes, weapon, damage);
            stats.damage = damage;
            stats.ammo = data.ammo ? itemName(*data.ammo) : std::string();
            stats.weight = data.weight;
            stats.value = static_cast<std::int32_t>(data.value);
        } else if (const auto armor = form.As<RE::TESObjectARMO>()) {
            const auto& data = armor->armorData;
            std::uint32_t rating = data.rating;
            stats.resistances = typedAmounts(data.damageTypes, nullptr, rating);
            stats.armorRating = rating;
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
     * Each damage type of a weapon's damage or an armor's resistances as the game has it, with its kind, for devbench.
     */
    std::vector<DamageTypeFacts> damageTypeFacts(const RE::TESForm& form)
    {
        const DamageTypes* types = nullptr;
        const auto weapon = form.As<RE::TESObjectWEAP>();
        if (weapon) {
            types = weapon->weaponData.damageTypes;
        } else if (const auto armor = form.As<RE::TESObjectARMO>()) {
            types = armor->armorData.damageTypes;
        }
        std::vector<DamageTypeFacts> facts;
        if (types) {
            for (const auto& [type, value] : *types) {
                if (type) {
                    facts.push_back({ .formId = type->GetFormID(), .resistance = resistanceName(*type), .id = damageKindOf(*type, weapon), .amount = value.i });
                }
            }
        }
        return facts;
    }
}
