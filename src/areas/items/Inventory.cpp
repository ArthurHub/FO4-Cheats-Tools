#include "Inventory.h"

#include <algorithm>
#include <vector>

#include "Config.h"
#include "items/GameText.h"
#include "items/ItemIndex.h"

namespace
{
    // the most rounds a weapon comes with, whatever its magazine
    constexpr int MAX_AMMO_WITH_WEAPON = 500;

    // how long a re-equip waits for the weapon to be drawn before it asks again: the engine ignores a draw asked just
    // after the weapon's last switch settled
    constexpr std::chrono::milliseconds DRAW_RETRY{ 250 };

    using StackCounts = std::vector<std::pair<const RE::BGSInventoryItem::Stack*, std::uint32_t>>;

    /**
     * Each stack of an item in the player's inventory with its count, read under the inventory's lock, as RobCo PALM
     * reads it on VR (TESObjectREFR::inventoryList at 0xF8).
     */
    StackCounts stackCounts(const RE::PlayerCharacter& player, const RE::TESBoundObject& object)
    {
        StackCounts counts;
        if (!player.inventoryList) {
            return counts;
        }
        const RE::BSAutoReadLock lock{ player.inventoryList->rwLock };
        for (const auto& item : player.inventoryList->data) {
            if (item.object != &object) {
                continue;
            }
            for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get()) {
                counts.emplace_back(stack, stack->GetCount());
            }
        }
        return counts;
    }

    /**
     * The ammo and magazine of a weapon as the game built it, with the mods of its default template that may change
     * either (Combined Arms' rifles get their caliber from a receiver): the instance data of the stack an add made or
     * grew, by the counts from before it. The base weapon's where no stack has instance data.
     */
    std::pair<RE::TESAmmo*, int> addedWeaponAmmo(const RE::PlayerCharacter& player, const RE::TESObjectWEAP& weapon, const StackCounts& before)
    {
        if (!player.inventoryList) {
            return cheats_tools::areas::items::weaponAmmo(weapon, nullptr);
        }
        const RE::BSAutoReadLock lock{ player.inventoryList->rwLock };
        for (const auto& item : player.inventoryList->data) {
            if (item.object != &weapon) {
                continue;
            }
            for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get()) {
                const auto old = std::ranges::find(before, stack, &StackCounts::value_type::first);
                if (old != before.end() && old->second >= stack->GetCount()) {
                    continue;
                }
                const auto extra = stack->extra ? stack->extra->GetByType<RE::ExtraInstanceData>() : nullptr;
                if (extra && extra->data) {
                    return cheats_tools::areas::items::weaponAmmo(weapon, extra->data.get());
                }
            }
        }
        return cheats_tools::areas::items::weaponAmmo(weapon, nullptr);
    }
}

namespace cheats_tools::areas::items
{
    /**
     * A form's name as the panel shows it: in UTF-8, without its sorting tag while the config hides them.
     */
    std::string itemName(const RE::TESForm& form)
    {
        const auto name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(form, false));
        return g_config.hideSortingTags ? std::string(cheats_tools::items::withoutTag(name)) : name;
    }

    /**
     * Adds an item to the player's inventory, silently, as RobCo PALM's Spawner does on VR
     * (TESObjectREFR::AddInventoryItem, address library 78185), and gives back how many the player has then
     * (GetInventoryObjectCount, 333415).
     */
    std::uint32_t addToPlayer(RE::PlayerCharacter& player, RE::TESBoundObject& object, const std::uint32_t count)
    {
        player.AddInventoryItem(&object, nullptr, count, nullptr, nullptr, nullptr);
        return player.GetInventoryObjectCount(&object);
    }

    /**
     * The ammo and magazine size of a weapon: its instance data's where it has one, as the game built it with its
     * mods, else the base weapon's.
     */
    std::pair<RE::TESAmmo*, int> weaponAmmo(const RE::TESObjectWEAP& weapon, const RE::TBO_InstanceData* instance)
    {
        if (instance) {
            const auto data = static_cast<const RE::TESObjectWEAP::InstanceData*>(instance);
            return { data->ammo, data->ammoCapacity };
        }
        return { weapon.weaponData.ammo, weapon.weaponData.ammoCapacity };
    }

    /**
     * The rounds in a number of magazines of an ammo: a magazine's size, 1 where it is 0, and 1 a magazine for ammo
     * that holds charges (its health, as a fusion core's), as a gatling laser's capacity counts its shots.
     */
    int roundsOf(const RE::TESAmmo& ammo, const int magazine, const int magazines)
    {
        const int capacity = ammo.data.health > 0 ? 1 : (std::max)(magazine, 1);
        return capacity * magazines;
    }

    /**
     * Adds an amount of an item to the player. A weapon brings iMagazinesWithWeapon magazines of its ammo, once whatever
     * the amount, at most MAX_AMMO_WITH_WEAPON rounds: the caliber and magazine of the weapon as the game built it
     * (addedWeaponAmmo).
     */
    Added addItem(RE::PlayerCharacter& player, RE::TESBoundObject& object, const std::uint32_t count)
    {
        const auto weapon = object.As<RE::TESObjectWEAP>();
        const auto before = weapon ? stackCounts(player, object) : StackCounts();
        Added added{ .have = addToPlayer(player, object, count) };
        const int magazines = g_config.magazinesWithWeapon;
        if (weapon && magazines > 0) {
            if (const auto [ammo, magazine] = addedWeaponAmmo(player, *weapon, before); ammo) {
                added.ammoCount = (std::min)(roundsOf(*ammo, magazine, magazines), MAX_AMMO_WITH_WEAPON);
                added.ammoName = itemName(*ammo);
                added.magazine = magazine;
                addToPlayer(player, *ammo, static_cast<std::uint32_t>(added.ammoCount));
                logger::info("Items: with {} x {} ({:08X})", added.ammoCount, added.ammoName, ammo->GetFormID());
            }
        }
        return added;
    }

    /**
     * The place of the equipped stack of an item in the player's inventory, none where no stack of it is equipped.
     */
    std::optional<std::uint32_t> equippedStack(RE::PlayerCharacter& player, const RE::TESBoundObject& object)
    {
        if (!player.inventoryList) {
            return std::nullopt;
        }
        const RE::BSAutoReadLock lock{ player.inventoryList->rwLock };
        for (auto& item : player.inventoryList->data) {
            if (item.object != &object) {
                continue;
            }
            std::uint32_t index = 0;
            for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
                if (stack->IsEquipped()) {
                    return index;
                }
            }
        }
        return std::nullopt;
    }

    /**
     * Unequips the equipped stack of an item and equips it again, so the game builds it anew, as its own
     * PostModifyInventoryItemMod (1153963) does after a mod write. False where no stack of it is equipped.
     */
    bool equipAgain(RE::PlayerCharacter& player, RE::TESBoundObject& object)
    {
        const auto manager = RE::ActorEquipManager::GetSingleton();
        const auto again = equippedStack(player, object);
        if (!manager || !again) {
            return false;
        }
        const RE::BGSObjectInstance unequip(&object, nullptr);
        manager->UnequipObject(&player, &unequip, 1, nullptr, 0xFFFFFFFF, false, false, true, false, nullptr);
        const RE::BGSObjectInstance equip(&object, nullptr);
        manager->EquipObject(&player, equip, *again, 1, nullptr, true, false, true, false, false);
        return true;
    }

    /**
     * Equips the gun or melee weapon in the player's hand again (equipAgain), so what the game works out as it equips a
     * weapon is worked out anew: its aim model's cone of fire takes the perk entry points then. None where no weapon of
     * the inventory is held (fists, a grenade). Read under the equipped items' lock, AIProcess::middleHigh's.
     */
    std::optional<Reequipped> reequipHeldWeapon(RE::PlayerCharacter& player)
    {
        RE::TESObjectWEAP* held = nullptr;
        if (const auto middleHigh = player.currentProcess ? player.currentProcess->middleHigh : nullptr) {
            const RE::BSAutoLock lock{ middleHigh->equippedItemsLock };
            for (const auto& equipped : middleHigh->equippedItems) {
                const auto weapon = equipped.item.object ? equipped.item.object->As<RE::TESObjectWEAP>() : nullptr;
                if (weapon && weapon->weaponData.type != RE::WEAPON_TYPE::kGrenade && weapon->weaponData.type != RE::WEAPON_TYPE::kMine) {
                    held = weapon;
                    break;
                }
            }
        }
        if (!held) {
            return std::nullopt;
        }
        Reequipped reequipped{ .name = itemName(*held), .drawn = player.GetWeaponMagicDrawn() };
        if (!equipAgain(player, *held)) {
            return std::nullopt;
        }
        logger::info("Items: {} equipped again", reequipped.name);
        return reequipped;
    }

    /**
     * Whether the held weapon is drawn again after a re-equip, where it was drawn before: the game's re-equip, its own
     * after a mod write too, at times leaves it holstered on VR, the hand empty until the trigger draws it. Until it is,
     * the game is asked to draw it (PlayerCharacter::DrawWeaponMagicHands, VR's vtable +0x648, as its own equip draw
     * calls it), again every DRAW_RETRY. True where it was not drawn before.
     */
    bool drawnAgain(const bool wasDrawn, const std::string& name, DrawAsk& ask)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!wasDrawn || !player || player->GetWeaponMagicDrawn()) {
            return true;
        }
        const auto now = std::chrono::steady_clock::now();
        if (!ask.at || now - *ask.at >= DRAW_RETRY) {
            ask.at = now;
            ++ask.asks;
            player->DrawWeaponMagicHands(true);
            logger::info("Items: {} is not drawn again after the re-equip, so it is drawn (ask {})", name, ask.asks);
        }
        return false;
    }
}
