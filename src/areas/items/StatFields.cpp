#include "StatFields.h"

#include <algorithm>
#include <array>
#include <format>
#include <limits>
#include <type_traits>
#include <vector>

#include "Inventory.h"
#include "StatsReader.h"
#include "areas/player/WeaponActions.h"
#include "core/common/Texts.h"
#include "core/game/Equipping.h"
#include "core/game/Forms.h"
#include "core/game/Inventory.h"

using cheats_tools::areas::items::StatItem;
using cheats_tools::items::ItemEdits;
using cheats_tools::items::ItemSheet;
using cheats_tools::items::SettingValue;
using cheats_tools::items::StatDef;
using cheats_tools::items::StatKind;
using cheats_tools::items::StatPlace;
using cheats_tools::items::StatRow;
using cheats_tools::items::TYPE_STAT;

namespace
{
    using WeaponData = RE::TESObjectWEAP::InstanceData;
    using ArmorData = RE::TESObjectARMO::InstanceData;
    using AimData = RE::BGSAimModel::Data;
    using DamageTypes = RE::BSTArray<RE::BSTTuple<RE::TESForm*, RE::BGSTypedFormValuePair::SharedVal>>;

    // the stat kept beside a weapon's data, in what a gun alone has
    constexpr std::string_view PROJECTILES = "projectiles";

    /**
     * A stat that is a member of a data struct of the game: how it is read and written, as the page has it.
     */
    template <class Data>
    struct Member
    {
        std::string_view id;
        SettingValue (*get)(const Data& data);
        void (*set)(Data& data, const SettingValue& value);
    };

    /**
     * A member as a stat: a float as it is, a whole number as one the page's rows take.
     */
    template <auto MEMBER, class Data>
    constexpr Member<Data> member(const std::string_view id)
    {
        return { .id = id,
            .get = [](const Data& data) -> SettingValue {
                if constexpr (std::is_same_v<std::remove_cvref_t<decltype(data.*MEMBER)>, float>) {
                    return data.*MEMBER;
                } else {
                    constexpr std::int64_t most = (std::numeric_limits<std::int32_t>::max)();
                    return static_cast<std::int32_t>((std::min)(static_cast<std::int64_t>(data.*MEMBER), most));
                }
            },
            .set =
                [](Data& data, const SettingValue& value) {
                    using Type = std::remove_cvref_t<decltype(data.*MEMBER)>;
                    if constexpr (std::is_same_v<Type, float>) {
                        data.*MEMBER = std::get<float>(value);
                    } else {
                        data.*MEMBER = static_cast<Type>(std::get<std::int32_t>(value));
                    }
                } };
    }

    constexpr std::array WEAPON_MEMBERS{
        member<&WeaponData::attackDamage, WeaponData>("damage"),
        member<&WeaponData::criticalDamageMult, WeaponData>("critDamage"),
        member<&WeaponData::criticalChargeBonus, WeaponData>("critCharge"),
        member<&WeaponData::speed, WeaponData>("speed"),
        member<&WeaponData::reloadSpeed, WeaponData>("reload"),
        member<&WeaponData::ammoCapacity, WeaponData>("capacity"),
        member<&WeaponData::attackActionPointCost, WeaponData>("apCost"),
        member<&WeaponData::reach, WeaponData>("reach"),
        member<&WeaponData::minRange, WeaponData>("rangeLeast"),
        member<&WeaponData::maxRange, WeaponData>("rangeMost"),
        member<&WeaponData::outOfRangeDamageMult, WeaponData>("outOfRange"),
        member<&WeaponData::weight, WeaponData>("weight"),
        member<&WeaponData::value, WeaponData>("value"),
    };

    constexpr std::array ARMOR_MEMBERS{
        member<&ArmorData::rating, ArmorData>("rating"),
        member<&ArmorData::weight, ArmorData>("weight"),
        member<&ArmorData::value, ArmorData>("value"),
    };

    constexpr std::array AIM_MEMBERS{
        member<&AimData::aimModelMinConeDegrees, AimData>("spreadLeast"),
        member<&AimData::aimModelMaxConeDegrees, AimData>("spreadMost"),
        member<&AimData::aimModelRecoilMinDegPerShot, AimData>("recoilLeast"),
        member<&AimData::aimModelRecoilMaxDegPerShot, AimData>("recoilMost"),
    };

    template <class Data, std::size_t N>
    std::optional<SettingValue> readMember(const std::array<Member<Data>, N>& members, const Data& data, const std::string_view id)
    {
        const auto found = std::ranges::find(members, id, &Member<Data>::id);
        return found == members.end() ? std::nullopt : std::optional(found->get(data));
    }

    template <class Data, std::size_t N>
    void writeMember(const std::array<Member<Data>, N>& members, Data& data, const std::string_view id, const SettingValue& value)
    {
        if (const auto found = std::ranges::find(members, id, &Member<Data>::id); found != members.end()) {
            found->set(data, value);
        }
    }

    bool isArmor(const StatItem& item)
    {
        return item.object->Is(RE::ENUM_FORM_ID::kARMO);
    }

    std::string typeStat(const RE::TESForm& type)
    {
        return std::format("{}{:08X}", TYPE_STAT, type.GetFormID());
    }

    DamageTypes* damageTypes(const StatItem& item)
    {
        return isArmor(item) ? static_cast<ArmorData*>(item.data())->damageTypes : static_cast<WeaponData*>(item.data())->damageTypes;
    }

    /**
     * The amount in an item's data of the damage type a stat's id names, null where it has none and for any other stat.
     */
    RE::BGSTypedFormValuePair::SharedVal* typedAmount(const StatItem& item, const std::string_view id)
    {
        const auto types = id.starts_with(TYPE_STAT) ? damageTypes(item) : nullptr;
        if (types) {
            for (auto& [type, value] : *types) {
                if (type && typeStat(*type) == id) {
                    return &value;
                }
            }
        }
        return nullptr;
    }

    /**
     * A damage type's name on the page: its kind, with its editor ID where a row before it has that name.
     */
    std::string typedName(const StatItem& item, const RE::TESForm& type, const std::vector<StatRow>& before)
    {
        const auto kind = cheats_tools::areas::items::damageKindOf(type, isArmor(item) ? nullptr : item.object);
        const auto key = "damageType." + kind;
        auto name = common::formatText(isArmor(item) ? "stat.typedResistance" : "stat.typedDamage", common::Texts::get().has(key) ? common::text(key) : kind);
        if (std::ranges::find(before, name, &StatRow::name) != before.end()) {
            const auto editorId = type.GetFormEditorID();
            name += std::format(" ({})", editorId && *editorId ? std::string(editorId) : std::format("{:08X}", type.GetFormID()));
        }
        return name;
    }

    std::string modNames(const f4cf::game::InventoryStack& stack)
    {
        std::string names;
        for (const auto& mod : stack.getMods()) {
            const auto form = mod.disabled == 0 && f4cf::game::isLiveMod(mod) ? RE::TESForm::GetFormByID(mod.objectID) : nullptr;
            if (const auto name = form ? cheats_tools::areas::items::itemName(*form) : std::string(); !name.empty()) {
                names += (names.empty() ? "" : ", ") + name;
            }
        }
        return names;
    }

    StatKind kindOf(const StatItem& item)
    {
        const auto weapon = item.object->As<RE::TESObjectWEAP>();
        return !weapon ? StatKind::Armor : weapon->IsGunWeapon() ? StatKind::Gun : weapon->IsThrownWeapon() ? StatKind::Thrown : StatKind::Melee;
    }

    /**
     * What a gun fires, by its name, else its editor ID; empty for none.
     */
    std::string projectileName(const RE::TESObjectWEAP& weapon, const WeaponData& data)
    {
        const auto projectile = weapon.GetProjectile(data.ammo, &data);
        if (!projectile) {
            return {};
        }
        auto name = f4cf::game::getFormName(*projectile);
        const auto editorId = projectile->GetFormEditorID();
        return name.empty() && editorId ? std::string(editorId) : name;
    }
}

namespace cheats_tools::areas::items
{
    /**
     * An item the player carries: the stack of a weapon or an armor at a place, or with -1 the equipped one, else its
     * first. The weapon in hand is as the game has it equipped. None where the player carries no such stack, and for
     * what is neither.
     */
    std::optional<StatItem> carriedItem(RE::PlayerCharacter& player, RE::TESBoundObject& object, const int place)
    {
        if (!object.Is(RE::ENUM_FORM_ID::kWEAP) && !object.Is(RE::ENUM_FORM_ID::kARMO)) {
            return std::nullopt;
        }
        const auto stacks = f4cf::game::getInventoryStacks(player, object);
        auto found = std::ranges::find_if(stacks, [&](const f4cf::game::InventoryStack& stack) {
            return place < 0 ? stack.isEquipped() : stack.index == static_cast<std::uint32_t>(place);
        });
        if (found == stacks.end() && place < 0) {
            found = stacks.begin();
        }
        if (found == stacks.end()) {
            return std::nullopt;
        }
        StatItem item{ .object = &object, .instance = found->getInstanceData(), .name = itemName(*found), .mods = modNames(*found) };
        if (const auto held = found->isEquipped() ? f4cf::game::getHeldWeapon(player) : std::nullopt; held && held->weapon == &object) {
            item.instance = held->instance;
            item.equipped = held->equipped;
        }
        return item;
    }

    /**
     * A stat's value in the game now, without what the weapon cheats that are on make of it; none for one the item has
     * not. A gun not in hand has its aim model record's, which the game copies as the gun is equipped.
     */
    std::optional<SettingValue> readStatOf(const StatItem& item, const std::string_view id)
    {
        if (const auto typed = typedAmount(item, id)) {
            return static_cast<std::int32_t>(typed->i);
        }
        if (isArmor(item)) {
            return readMember(ARMOR_MEMBERS, *static_cast<const ArmorData*>(item.data()), id);
        }
        const auto& data = *static_cast<const WeaponData*>(item.data());
        if (id == PROJECTILES) {
            return data.rangedData ? std::optional<SettingValue>(std::int32_t{ data.rangedData->numProjectiles }) : std::nullopt;
        }
        const auto before = player::beforeWeaponCheats(data);
        if (before.speed && id == "speed") {
            return *before.speed;
        }
        if (before.recoil && id == "recoilLeast") {
            return before.recoil->minDegPerShot;
        }
        if (before.recoil && id == "recoilMost") {
            return before.recoil->maxDegPerShot;
        }
        const auto aim = item.aimModel() ? &item.aimModel()->aimModelData : data.aimModel ? &data.aimModel->aimModelData : nullptr;
        if (const auto value = aim ? readMember(AIM_MEMBERS, *aim, id) : std::nullopt) {
            return value;
        }
        return readMember(WEAPON_MEMBERS, data, id);
    }

    /**
     * Writes a stat of an item, an aim model's only while the item is the weapon in hand. Nothing written is shared with
     * another item but a record's data: the game makes each instance its own copy of the damage types and of what a gun
     * fires (TESObjectWEAP::InstanceData::operator=, 91210), and each equipped gun its own aim model
     * (EquippedWeaponData's constructor, 420919).
     */
    void writeStat(const StatItem& item, const std::string_view id, const SettingValue& value)
    {
        if (const auto typed = typedAmount(item, id)) {
            typed->i = static_cast<std::uint32_t>(std::get<std::int32_t>(value));
            return;
        }
        if (isArmor(item)) {
            writeMember(ARMOR_MEMBERS, *static_cast<ArmorData*>(item.data()), id, value);
            return;
        }
        auto& data = *static_cast<WeaponData*>(item.data());
        if (id == PROJECTILES) {
            if (data.rangedData) {
                data.rangedData->numProjectiles = static_cast<std::int8_t>(std::get<std::int32_t>(value));
            }
            return;
        }
        if (const auto def = cheats_tools::items::statDef(id); def && def->place == StatPlace::AimModel) {
            if (const auto aim = item.aimModel()) {
                writeMember(AIM_MEMBERS, aim->aimModelData, id, value);
            }
            return;
        }
        writeMember(WEAPON_MEMBERS, data, id, value);
    }

    /**
     * A stat's name in a sentence: its text, or a damage type's.
     */
    std::string statName(const StatItem& item, const std::string& id)
    {
        if (const auto types = id.starts_with(TYPE_STAT) ? damageTypes(item) : nullptr) {
            for (const auto& [type, value] : *types) {
                if (type && typeStat(*type) == id) {
                    return typedName(item, *type, {});
                }
            }
        }
        return common::text("stat." + id);
    }

    /**
     * Everything the page shows of an item, with the values from before what is changed of it (`edits`, null for none).
     * The spread and recoil of a gun not in hand are read only, a changed one shown as it is once the gun is in hand.
     */
    ItemSheet readSheet(const StatItem& item, const ItemEdits* edits)
    {
        ItemSheet sheet{ .kind = kindOf(item), .mods = item.mods, .ownData = static_cast<bool>(item.instance) };
        const auto add = [&](const StatDef& def, const std::string& id, const std::string_view section, std::string name) {
            const auto edit = edits ? edits->find(id) : nullptr;
            const bool readOnly = def.place == StatPlace::AimModel && !item.aimModel();
            const auto value = edit && readOnly ? std::optional(edit->value) : readStatOf(item, id);
            if (value) {
                sheet.stats.push_back({ .id = id,
                    .section = std::string(section),
                    .name = std::move(name),
                    .value = *value,
                    .start = edit ? std::optional(edit->original) : std::nullopt,
                    .readOnly = readOnly });
            }
        };
        const auto types = damageTypes(item);
        for (const auto& def : cheats_tools::items::statDefs()) {
            if (!def.isOf(sheet.kind)) {
                continue;
            }
            add(def, std::string(def.id), def.section, {});
            if (types && (def.id == "damage" || def.id == "rating")) {
                for (const auto& [type, value] : *types) {
                    if (type) {
                        const auto id = typeStat(*type);
                        add(*cheats_tools::items::statDef(id), id, def.section, typedName(item, *type, sheet.stats));
                    }
                }
            }
        }
        if (const auto weapon = item.object->As<RE::TESObjectWEAP>()) {
            auto& data = *static_cast<WeaponData*>(item.data());
            sheet.ammo = data.ammo ? itemName(*data.ammo) : std::string();
            if (sheet.kind == StatKind::Gun) {
                sheet.shotsPerSecond = weapon->GetShotsPerSecond(&data);
                sheet.projectile = projectileName(*weapon, data);
            }
        }
        return sheet;
    }
}
