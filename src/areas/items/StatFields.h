#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "items/ItemEdits.h"

namespace cheats_tools::areas::items
{
    /**
     * A weapon or an armor of the player's as its stats are read and written: its record, the data it has of its own,
     * null where it has none, and what the game made of the weapon in hand as it was equipped, null for any other item;
     * with its name and its mods' names.
     */
    struct StatItem
    {
        RE::TESBoundObject* object = nullptr;
        RE::BSTSmartPointer<RE::TBO_InstanceData> instance;
        RE::NiPointer<RE::EquippedWeaponData> equipped;
        std::string name;
        std::string mods;

        /**
         * The item's data: its own, else its record's, which every copy of the item shares.
         */
        [[nodiscard]] RE::TBO_InstanceData* data() const
        {
            return instance ? instance.get() : const_cast<RE::TBO_InstanceData*>(object->GetBaseInstanceData());
        }

        [[nodiscard]] RE::AimModel* aimModel() const
        {
            return equipped ? equipped->aimModel : nullptr;
        }
    };

    std::optional<StatItem> carriedItem(RE::PlayerCharacter& player, RE::TESBoundObject& object, int place);
    std::optional<cheats_tools::items::SettingValue> readStatOf(const StatItem& item, std::string_view id);
    void writeStat(const StatItem& item, std::string_view id, const cheats_tools::items::SettingValue& value);
    std::string statName(const StatItem& item, const std::string& id);
    cheats_tools::items::ItemSheet readSheet(const StatItem& item, const cheats_tools::items::ItemEdits* edits);
}
