#include "WeaponActions.h"

#include <format>
#include <optional>
#include <string>

#include "areas/items/Inventory.h"
#include "core/common/Texts.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::player::AimRecoil;
    using cheats_tools::player::NO_RECOIL;
    using cheats_tools::player::WeaponCheatsOn;
    using cheats_tools::player::WeaponValues;

    // VR's own recoil and kickback, which No recoil holds off in VR (tried in the headset: both at 0 stop the kick);
    // ROCK forces both on
#ifdef ENABLE_FALLOUT_VR
    constexpr auto USE_RECOIL_SETTING = "bUseRecoil:VR";
    constexpr auto USE_KICKBACK_SETTING = "bUseKickback:VR";
#endif

    /**
     * The weapon in the player's hand as the game has it equipped: its record, its instance data (none where it has
     * none of its own), and its equipped data, which holds the aim model built as it was equipped. Held, so neither
     * goes while the cheats keep their changes.
     */
    struct HeldWeapon
    {
        RE::TESObjectWEAP* weapon = nullptr;
        RE::BSTSmartPointer<RE::TBO_InstanceData> instance;
        RE::NiPointer<RE::EquippedItemData> equipped;

        [[nodiscard]] bool sameAs(const HeldWeapon& other) const
        {
            return weapon == other.weapon && instance.get() == other.instance.get() && equipped.get() == other.equipped.get();
        }
    };

    /**
     * What the cheats changed of the held weapon, and what it was: its data (the instance's, else the record's), and on
     * flat the recoil of the aim model built as it was equipped.
     */
    struct Changed
    {
        HeldWeapon held;
        RE::TESObjectWEAP::InstanceData* data = nullptr;
        WeaponValues original;
        RE::AimModel* aimModel = nullptr;
        AimRecoil recoil;
        WeaponCheatsOn applied;
    };

    // the one hold the weapon cheats share, on while any of them is: no key of a text
    constexpr auto WEAPON_HOLD = "weaponInHand";

    HeldSettings* g_settings = nullptr;
    CheatHolds* g_holds = nullptr;
    WeaponCheatsOn g_on;
    std::optional<Changed> g_changed;

    RE::PlayerCharacter* loadedPlayer()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? player : nullptr;
    }

    /**
     * The gun or melee weapon in the player's hand, none for fists, a grenade or a mine. Read under the equipped items'
     * lock, AIProcess::middleHigh's.
     */
    std::optional<HeldWeapon> heldWeapon(RE::PlayerCharacter& player)
    {
        const auto middleHigh = player.currentProcess ? player.currentProcess->middleHigh : nullptr;
        if (!middleHigh) {
            return std::nullopt;
        }
        const RE::BSAutoLock lock{ middleHigh->equippedItemsLock };
        for (const auto& equipped : middleHigh->equippedItems) {
            const auto weapon = equipped.item.object ? equipped.item.object->As<RE::TESObjectWEAP>() : nullptr;
            if (weapon && weapon->weaponData.type != RE::WEAPON_TYPE::kGrenade && weapon->weaponData.type != RE::WEAPON_TYPE::kMine) {
                return HeldWeapon{ .weapon = weapon, .instance = equipped.item.instanceData, .equipped = equipped.data };
            }
        }
        return std::nullopt;
    }

    /**
     * The aim model the game built as the held weapon was equipped, with its own copy of the aim model's data, none
     * where it has none.
     */
    RE::AimModel* equippedAimModel(const HeldWeapon& held)
    {
        const auto data = held.equipped ? static_cast<RE::EquippedWeaponData*>(held.equipped.get()) : nullptr;
        return data ? data->aimModel : nullptr;
    }

    /**
     * Changes the held weapon as the cheats that are on want it: its speed and flags in its instance data, else in its
     * record, which every copy shares; on flat, No recoil sets the recoil per shot of the aim model the game built as it
     * was equipped to nothing, that aim model the equipped weapon's own.
     */
    Changed applyTo(HeldWeapon held)
    {
        Changed changed{ .held = std::move(held), .applied = g_on };
        const auto& weapon = *changed.held.weapon;
        changed.data = changed.held.instance ? static_cast<RE::TESObjectWEAP::InstanceData*>(changed.held.instance.get()) : &changed.held.weapon->weaponData;
        changed.original = { .speed = changed.data->speed, .flags = changed.data->flags.underlying() };
        const auto values = cheats_tools::player::changedWeapon(changed.original, weapon.IsGunWeapon(), g_on);
        changed.data->speed = values.speed;
        changed.data->flags = static_cast<RE::WEAPON_FLAGS>(values.flags);
#ifndef ENABLE_FALLOUT_VR
        if (g_on.noRecoil) {
            if (const auto aimModel = equippedAimModel(changed.held)) {
                auto& data = aimModel->aimModelData;
                changed.aimModel = aimModel;
                changed.recoil = { .minDegPerShot = data.aimModelRecoilMinDegPerShot, .maxDegPerShot = data.aimModelRecoilMaxDegPerShot };
                data.aimModelRecoilMinDegPerShot = 0.0f;
                data.aimModelRecoilMaxDegPerShot = 0.0f;
            }
        }
#endif
        logger::info("Player: {} changed for the weapon cheats ({}), speed {} to {}, flags {:X} to {:X}",
            cheats_tools::areas::items::itemName(weapon),
            changed.held.instance ? "its instance" : "its record",
            changed.original.speed,
            values.speed,
            changed.original.flags,
            values.flags);
        return changed;
    }

    /**
     * Puts the weapon the cheats changed back as it was: its speed, its flags and its aim model's recoil, while the
     * equipped data that holds that aim model is still the one changed.
     */
    void putBack(const Changed& changed)
    {
        changed.data->speed = changed.original.speed;
        changed.data->flags = static_cast<RE::WEAPON_FLAGS>(changed.original.flags);
        if (changed.aimModel) {
            changed.aimModel->aimModelData.aimModelRecoilMinDegPerShot = changed.recoil.minDegPerShot;
            changed.aimModel->aimModelData.aimModelRecoilMaxDegPerShot = changed.recoil.maxDegPerShot;
        }
        logger::info("Player: {} put back after the weapon cheats", cheats_tools::areas::items::itemName(*changed.held.weapon));
    }

    void putBackChanged()
    {
        if (g_changed) {
            putBack(*g_changed);
            g_changed.reset();
        }
    }

    /**
     * Brings the held weapon in line with the cheats that are on: a weapon changed for other cheats, or no longer in
     * hand, is put back, and the one in hand changed.
     */
    void syncHeldWeapon()
    {
        const auto player = loadedPlayer();
        const auto held = player ? heldWeapon(*player) : std::nullopt;
        if (g_changed && (!held || !held->sameAs(g_changed->held) || g_changed->applied != g_on)) {
            putBackChanged();
        }
        if (held && !g_changed && g_on.any()) {
            g_changed = applyTo(*held);
        }
    }

    ActionResult switched(const std::string& id, const bool on)
    {
        auto result = ActionResult::done(common::formatText(on ? "player.cheat.on" : "player.cheat.off", common::text("action." + id)));
        result.data = { { "on", on } };
        return result;
    }

    /**
     * The steps of the weapon cheats' hold: the weapon in hand changed, followed each frame as another is equipped,
     * and put back; a load puts it back, as its record stays changed in memory, with every weapon cheat off.
     */
    HoldSteps weaponSteps()
    {
        return { .apply =
                     [] {
                         syncHeldWeapon();
                         return true;
                     },
            .putBack =
                [] {
                    putBackChanged();
                },
            .afterLoad =
                [] {
                    g_on = {};
                    putBackChanged();
                },
            .keep =
                [] {
                    syncHeldWeapon();
                } };
    }

    /**
     * A cheat that changes the weapon in hand, and the next one equipped, while on (`flag`, one of g_on's); off, the
     * weapon is as it was. The hold is given again as a cheat goes on or off, so the weapon is changed for the cheats
     * that are on now, and released with the last one, so no save keeps the change.
     */
    Action weaponCheat(const char* id, bool WeaponCheatsOn::* flag)
    {
        auto turn = [=](const bool on) {
            g_on.*flag = on;
            if (g_on.any()) {
                g_holds->hold(WEAPON_HOLD, weaponSteps());
            } else {
                g_holds->release(WEAPON_HOLD);
            }
            logger::info("Player: {} {}", id, on ? "on" : "off");
            return switched(id, on);
        };
        return { .id = id,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [=](const Params& params) {
                    const bool on = params.getBool("on");
                    return loadedPlayer() || !on ? turn(on) : ActionResult::refused(common::text("player.noGame"));
                },
            .isOn =
                [=] {
                    return g_on.*flag;
                },
            .turnOff =
                [=] {
                    return turn(false);
                } };
    }

#ifdef ENABLE_FALLOUT_VR
    /**
     * No recoil in VR: the game's own recoil and kickback settings held off while on, put back as it goes off and at a
     * load (the session tracker's held settings).
     */
    Action vrNoRecoil()
    {
        auto turn = [](const bool on) {
            if (on) {
                if (!g_settings->hold(USE_RECOIL_SETTING, false) || !g_settings->hold(USE_KICKBACK_SETTING, false)) {
                    g_settings->putBack(USE_RECOIL_SETTING);
                    return ActionResult::failed(common::formatText("player.noSetting", USE_RECOIL_SETTING));
                }
            } else {
                g_settings->putBack(USE_RECOIL_SETTING);
                g_settings->putBack(USE_KICKBACK_SETTING);
            }
            logger::info("Player: {} {}", NO_RECOIL, on ? "on" : "off");
            return switched(NO_RECOIL, on);
        };
        return { .id = NO_RECOIL,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [=](const Params& params) {
                    const bool on = params.getBool("on");
                    return loadedPlayer() || !on ? turn(on) : ActionResult::refused(common::text("player.noGame"));
                },
            .isOn =
                [] {
                    return g_settings->isHeld(USE_RECOIL_SETTING);
                },
            .turnOff =
                [=] {
                    return turn(false);
                } };
    }
#endif
}

namespace cheats_tools::areas::player
{
    /**
     * Registers the cheats that change the weapon in hand: Rapid fire and Automatic, and No recoil, which in VR holds
     * the game's own recoil settings off and on flat sets the equipped aim model's recoil to nothing.
     */
    void registerWeaponActions(ActionRegistry& registry, HeldSettings& settings, CheatHolds& holds)
    {
        g_settings = &settings;
        g_holds = &holds;
#ifdef ENABLE_FALLOUT_VR
        registry.add(vrNoRecoil());
#else
        registry.add(weaponCheat(NO_RECOIL, &WeaponCheatsOn::noRecoil));
#endif
        registry.add(weaponCheat(RAPID_FIRE, &WeaponCheatsOn::rapidFire));
        registry.add(weaponCheat(AUTOMATIC, &WeaponCheatsOn::automatic));
    }

    /**
     * The weapon cheats' states for devbench's `player`, by their ids without "player.".
     */
    void addWeaponCheats(json& cheats)
    {
#ifdef ENABLE_FALLOUT_VR
        cheats["noRecoil"] = g_settings && g_settings->isHeld(USE_RECOIL_SETTING);
#else
        cheats["noRecoil"] = g_on.noRecoil;
#endif
        cheats["rapidFire"] = g_on.rapidFire;
        cheats["automatic"] = g_on.automatic;
    }

    /**
     * The weapon in hand for devbench's `player`: its name, whether it has its own instance data, its speed, flags and
     * automatic flag as they are now, its aim model's recoil per shot, and what the cheats changed and from what.
     */
    json readHeldWeapon()
    {
        const auto player = loadedPlayer();
        const auto held = player ? heldWeapon(*player) : std::nullopt;
        if (!held) {
            return json();
        }
        const auto data = held->instance ? static_cast<RE::TESObjectWEAP::InstanceData*>(held->instance.get()) : &held->weapon->weaponData;
        json weapon{ { "name", cheats_tools::areas::items::itemName(*held->weapon) },
            { "form", std::format("{:08X}", held->weapon->GetFormID()) },
            { "ownInstance", static_cast<bool>(held->instance) },
            { "gun", held->weapon->IsGunWeapon() },
            { "speed", data->speed },
            { "flags", std::format("{:X}", data->flags.underlying()) },
            { "automatic", (data->flags.underlying() & cheats_tools::player::AUTOMATIC_FLAG) != 0 },
            { "changed", json() } };
        if (const auto aimModel = equippedAimModel(*held)) {
            weapon["recoil"] = { { "min", aimModel->aimModelData.aimModelRecoilMinDegPerShot }, { "max", aimModel->aimModelData.aimModelRecoilMaxDegPerShot } };
        }
        if (g_changed && g_changed->held.sameAs(*held)) {
            weapon["changed"] = { { "speed", g_changed->original.speed }, { "flags", std::format("{:X}", g_changed->original.flags) } };
        }
        return weapon;
    }
}
