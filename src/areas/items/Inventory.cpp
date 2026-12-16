#include "Inventory.h"

#include <algorithm>
#include <vector>

#include "Config.h"
#include "core/game/Forms.h"
#include "core/game/Inventory.h"
#include "items/ItemIndex.h"

using f4cf::game::addToInventory;
using f4cf::game::getInventoryStacks;
using f4cf::game::InventoryStack;

namespace
{
    // the most rounds a weapon comes with, whatever its magazine
    constexpr int MAX_AMMO_WITH_WEAPON = 500;

    /**
     * The ammo and magazine of a weapon as the game built it, with the mods of its default template that may change
     * either (Combined Arms' rifles get their caliber from a receiver): the instance data of the stack an add made or
     * grew, by the stacks from before it. The base weapon's where no stack has instance data.
     */
    std::pair<RE::TESAmmo*, int> addedWeaponAmmo(RE::PlayerCharacter& player, const RE::TESObjectWEAP& weapon, const std::vector<InventoryStack>& before)
    {
        for (const auto& stack : getInventoryStacks(player, weapon)) {
            const auto old = std::ranges::find_if(before, [&](const InventoryStack& was) {
                return was.isSameStack(stack);
            });
            if (old != before.end() && old->count >= stack.count) {
                continue;
            }
            if (const auto data = stack.getInstanceData()) {
                return cheats_tools::areas::items::weaponAmmo(weapon, data.get());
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
        const auto name = f4cf::game::getFormName(form);
        return g_config.hideSortingTags ? std::string(cheats_tools::items::withoutTag(name)) : name;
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
        const auto before = weapon ? getInventoryStacks(player, object) : std::vector<InventoryStack>();
        Added added{ .have = addToInventory(player, object, count) };
        const int magazines = g_config.magazinesWithWeapon;
        if (weapon && magazines > 0) {
            if (const auto [ammo, magazine] = addedWeaponAmmo(player, *weapon, before); ammo) {
                added.ammoCount = (std::min)(roundsOf(*ammo, magazine, magazines), MAX_AMMO_WITH_WEAPON);
                added.ammoName = itemName(*ammo);
                added.magazine = magazine;
                addToInventory(player, *ammo, static_cast<std::uint32_t>(added.ammoCount));
                logger::info("Items: with {} x {} ({:08X})", added.ammoCount, added.ammoName, ammo->GetFormID());
            }
        }
        return added;
    }
}
