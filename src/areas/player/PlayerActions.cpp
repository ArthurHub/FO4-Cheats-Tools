#include "PlayerActions.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Config.h"
#include "areas/developer/SessionActions.h"
#include "areas/items/Inventory.h"
#include "core/common/Texts.h"
#include "game/EntryPointHook.h"
#include "game/GameSettings.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::areas::player;
    namespace entry_points = cheats_tools::game::entry_points;
    using RE::BGSEntryPoint::ENTRY_POINT;

    /**
     * A cheat through the entry-point hook: its entry points and the results it gives the player, as Cheat Terminal's
     * perks have them (Modding-Reference F4VR Analysis/silver/Cheat-Terminal_RE_REFERENCE.md, the perk entry-point
     * table), and whether the game reads them as it equips a weapon and keeps them (`atEquip`).
     */
    struct HookCheat
    {
        const char* id;
        std::vector<std::pair<ENTRY_POINT, float>> results;
        bool atEquip = false;
    };

    // No spread is flat's alone: a VR player's shots take no cone of fire (the Submachine Gun's cone times 20 through
    // the hook, and bIgnoreConeOfFireCalculationsForPlayer:VR off, still put every shot where the gun points, tried in
    // the headset), so it has nothing to do there. The cone is set as the weapon is equipped (AimModel's visitors call
    // kModConeOfFireMult then, not per shot), so it is atEquip.
    const std::vector<HookCheat> HOOK_CHEATS{
#ifndef ENABLE_FALLOUT_VR
        { .id = NO_SPREAD, .results = { { ENTRY_POINT::kModConeOfFireMult, 0.0f } }, .atEquip = true },
#endif
        { .id = PERFECT_STEALTH, .results = { { ENTRY_POINT::kSetUndetectable, 1.0f } } },
    };

    // the game settings the cheats hold, and the value each holds (the game's: fAVDCarryWeightBase 200,
    // fJumpFallHeightMin 600); the VR settings that make the engine keep god mode and immortality in Survival
    constexpr auto CARRY_WEIGHT_SETTING = "fAVDCarryWeightBase";
    constexpr float INFINITE_CARRY_WEIGHT_BASE = 999999.0f;
    constexpr auto FALL_HEIGHT_SETTING = "fJumpFallHeightMin";
    constexpr float NO_FALL_DAMAGE_HEIGHT = 1000000.0f;
    constexpr auto JUMP_HEIGHT_SETTING = "fJumpHeightMin";
    // VR's settings that force god mode and immortality in a Survival save; flat has none
#ifdef ENABLE_FALLOUT_VR
    constexpr const char* FORCE_GOD_MODE_SETTING = "bForceGodMode:VR";
    constexpr const char* FORCE_IMMORTAL_SETTING = "bForceImmortal:VR";
#else
    constexpr const char* FORCE_GOD_MODE_SETTING = nullptr;
    constexpr const char* FORCE_IMMORTAL_SETTING = nullptr;
#endif

    // the limits of the values' rows
    constexpr float MAX_RADIATION = 1000.0f;
    constexpr float MAX_CARRY_WEIGHT_BONUS = 100000.0f;
    constexpr float MIN_MULT = 0.1f;
    constexpr float MAX_MULT = 10.0f;
    constexpr float MIN_JUMP_HEIGHT = 10.0f;
    constexpr float MAX_JUMP_HEIGHT = 10000.0f;
    constexpr int MAX_SPECIAL = 99;
    constexpr int SPECIAL_CAP = 11;
    constexpr int MAX_LEVEL = 999;
    constexpr int MAX_XP = 1000000;
    constexpr int MAX_PERK_POINTS = 255;

    // the ranges of the value rows' sliders, where they are not the game's: an action takes its own wider one
    constexpr float ROW_MAX_CARRY_WEIGHT_BONUS = 5000.0f;
    constexpr float ROW_MAX_MULT = 5.0f;
    constexpr float ROW_MAX_JUMP_HEIGHT = 1000.0f;
    constexpr int ROW_MAX_LEVEL = 300;

    // SpeedMult and AnimationMult are percentages: 100 is the game's 1×
    constexpr float PERCENT_SCALE = 100.0f;

    /**
     * What the cheats the DLL refills each frame keep between frames.
     */
    struct Refills
    {
        bool infiniteAmmo = false;
        // each ammo, grenade or mine fired while infinite ammo is on, by its form, and the count it is held at
        std::map<RE::TESBoundObject*, std::uint32_t> ammoHeld;
        bool noReload = false;
        bool infiniteAP = false;
        bool noRadiation = false;
        float radsHeld = 0.0f;
    };

    /**
     * A weapon a hook cheat equipped again while it was drawn, to draw again until it is or `until` passes.
     */
    struct Redraw
    {
        cheats_tools::areas::items::Reequipped weapon;
        cheats_tools::areas::items::DrawAsk ask;
        std::chrono::steady_clock::time_point until;
    };

    // how long a re-equipped weapon is asked to draw again before it is left to the trigger
    constexpr std::chrono::seconds REDRAW_TIMEOUT{ 3 };

    // the session tracker's held settings, given at registration
    HeldSettings* g_settings = nullptr;
    Refills g_refills;
    std::optional<Redraw> g_redraw;

    // the SPECIAL stats by name, in the order of SPECIAL_IDS
    constexpr std::array<const char*, 7> SPECIAL_STATS{ "strength", "perception", "endurance", "charisma", "intelligence", "agility", "luck" };

    RE::PlayerCharacter* loadedPlayer()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? player : nullptr;
    }

    RE::ActorValue& actorValues()
    {
        return *RE::ActorValue::GetSingleton();
    }

    /**
     * A SPECIAL stat's actor value by its name, null for another name.
     */
    RE::ActorValueInfo* specialStat(const std::string& name)
    {
        auto& values = actorValues();
        const std::array<RE::ActorValueInfo*, 7> stats{ values.strength, values.perception, values.endurance, values.charisma, values.intelligence, values.agility, values.luck };
        const auto found = std::ranges::find_if(SPECIAL_STATS, [&](const char* stat) {
            return name == stat;
        });
        return found == SPECIAL_STATS.end() ? nullptr : stats[static_cast<std::size_t>(found - SPECIAL_STATS.begin())];
    }

    /**
     * Carry weight is derived from its game setting and Strength, and the engine keeps the result as the value's
     * stored base until Strength changes. Dropping that base and the cached values has it computed again, as
     * Actor::ResetDerivedActorValues does for every derived value.
     */
    void refreshCarryWeight(RE::PlayerCharacter& player)
    {
        player.avStorage.RemoveBaseActorValue(*actorValues().carryWeight);
        player.ClearCachedActorValues(false);
    }

    /**
     * Holds a game setting in the session tracker, which puts it back at a load; `onPutBack` runs after it goes back.
     * False, logged, where the game has no such setting of the value's kind.
     */
    bool holdSetting(const char* name, const SettingValue& value, std::function<void()> onPutBack = {})
    {
        if (g_settings->hold(name, value, std::move(onPutBack))) {
            return true;
        }
        logger::warn("Player: no {} setting {} to hold", std::holds_alternative<float>(value) ? "float" : "binary", name);
        return false;
    }

    /**
     * Brings radiation to a target. The game keeps rads as damage that counts up from a maximum of 0, so both ways
     * go through the damage modifier: restoring would clamp it to 0.
     */
    void setRads(RE::PlayerCharacter& player, const float target)
    {
        const auto& rads = *actorValues().rads;
        player.ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, rads, target - player.GetActorValue(rads));
    }

    /**
     * Brings an actor value's current value to a target through its damage: restoring raises it toward its maximum,
     * damage lowers it.
     */
    void setCurrent(RE::PlayerCharacter& player, const RE::ActorValueInfo& info, const float target)
    {
        const float delta = target - player.GetActorValue(info);
        if (delta > 0.0f) {
            player.RestoreActorValue(info, delta);
        } else if (delta < 0.0f) {
            player.ModActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, info, delta);
        }
    }

    /**
     * Brings an actor value's current value to a target through its base value, so its modifiers (perks, chems) stay
     * on top of it.
     */
    void setThroughBase(RE::PlayerCharacter& player, const RE::ActorValueInfo& info, const float target)
    {
        const float delta = target - player.GetActorValue(info);
        player.SetBaseActorValue(info, player.GetBaseActorValue(info) + delta);
    }

    ActionResult noGame()
    {
        return ActionResult::refused(common::text("player.noGame"));
    }

    std::string actionName(const std::string& id)
    {
        return common::text("action." + id);
    }

    ActionResult switched(const std::string& id, const bool on)
    {
        auto result = ActionResult::done(common::formatText(on ? "player.cheat.on" : "player.cheat.off", actionName(id)));
        result.data = { { "on", on } };
        return result;
    }

    ActionResult outOfRange(const std::string& id, const float min, const float max)
    {
        return ActionResult::refused(common::formatText("player.value.range", actionName(id), min, max));
    }

    ActionResult valueSet(const std::string& id, const float value)
    {
        auto result = ActionResult::done(common::formatText("player.value.set", actionName(id), value));
        result.data = { { "value", value } };
        return result;
    }

    /**
     * A flag cheat the console has too: god mode or immortality. The engine ignores the flag in a Survival save
     * (PlayerCharacter::IsGodMode and IsImmortal check the difficulty), so there the mod also holds the VR setting
     * that forces it. F4SEPlugins' survivalunlock patches that check out, and then the flag alone holds. Flat has no
     * such setting (`forceSetting` null): there the flag alone is set.
     */
    Action flagCheat(const char* id, void (*setFlag)(bool), bool (*isSet)(RE::PlayerCharacter&), const char* forceSetting)
    {
        auto turn = [=](const bool on) {
            setFlag(on);
            if (forceSetting && on && cheats_tools::areas::developer::isSurvival()) {
                holdSetting(forceSetting, true);
            } else if (forceSetting && !on) {
                g_settings->putBack(forceSetting);
            }
            logger::info("Player: {} {}", id, on ? "on" : "off");
            return switched(id, on);
        };
        return { .id = id,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [=](const Params& params) {
                    return loadedPlayer() ? turn(params.getBool("on")) : noGame();
                },
            .isOn =
                [=] {
                    const auto p = loadedPlayer();
                    return p && isSet(*p);
                },
            .turnOff =
                [=] {
                    return turn(false);
                } };
    }

    /**
     * No clip: the player's collision, as the console's tcl toggles it, set to the state asked for.
     */
    ActionResult setNoClip(const bool on)
    {
        if (RE::TES::IsCollisionDisabled() != on) {
            RE::TES::GetSingleton()->ToggleCollision();
        }
        logger::info("Player: no clip {}", on ? "on" : "off");
        return switched(NO_CLIP, on);
    }

    /**
     * A cheat that holds a game setting while on, and puts it back off. Carry weight is computed again each time its
     * setting changes, by the cheat or by a load putting it back.
     */
    Action settingCheat(const char* id, const char* setting, const float heldValue, const bool carryWeight)
    {
        auto turn = [=](const bool on) {
            const auto p = loadedPlayer();
            if (!p) {
                return noGame();
            }
            if (!on) {
                g_settings->putBack(setting);
                return switched(id, on);
            }
            std::function<void()> onPutBack;
            if (carryWeight) {
                onPutBack = [] {
                    if (const auto player = loadedPlayer()) {
                        refreshCarryWeight(*player);
                    }
                };
            }
            if (!holdSetting(setting, heldValue, std::move(onPutBack))) {
                return ActionResult::failed(common::formatText("player.noSetting", setting));
            }
            if (carryWeight) {
                refreshCarryWeight(*p);
            }
            return switched(id, on);
        };
        return { .id = id,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [=](const Params& params) {
                    return turn(params.getBool("on"));
                },
            .isOn =
                [=] {
                    return g_settings->isHeld(setting);
                },
            .turnOff =
                [=] {
                    return turn(false);
                } };
    }

    /**
     * A cheat the DLL refills each frame while on: its flag in the refills' state.
     */
    Action refillCheat(const char* id, bool Refills::* flag, std::function<void(RE::PlayerCharacter&, bool)> onChange = {})
    {
        auto turn = [=](const bool on) {
            const auto p = loadedPlayer();
            if (!p) {
                return noGame();
            }
            g_refills.*flag = on;
            if (onChange) {
                onChange(*p, on);
            }
            logger::info("Player: {} {}", id, on ? "on" : "off");
            return switched(id, on);
        };
        return { .id = id,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [=](const Params& params) {
                    return turn(params.getBool("on"));
                },
            .isOn =
                [=] {
                    return g_refills.*flag;
                },
            .turnOff =
                [=] {
                    return turn(false);
                } };
    }

    /**
     * A cheat through the perk entry-point hook: while on, each of its entry points gives the player the result set
     * here, whatever the perks give. Refused, saying why, where the hook did not go in; turning it off always works.
     * An entry point the game reads as it equips a weapon and keeps (`atEquip`: the aim model's cone of fire) takes the
     * change only at the next equip, so turning the cheat on or off equips the held weapon again, drawn again by
     * `onFrameUpdate` where it was drawn.
     */
    Action hookCheat(const char* id, std::vector<std::pair<entry_points::EntryPoint, float>> results, const bool atEquip)
    {
        auto turn = [=](const bool on) {
            for (const auto& [entryPoint, value] : results) {
                if (on) {
                    entry_points::setPlayerResult(entryPoint, value);
                } else {
                    entry_points::clearPlayerResult(entryPoint);
                }
            }
            if (const auto p = loadedPlayer(); p && atEquip) {
                if (auto weapon = cheats_tools::areas::items::reequipHeldWeapon(*p); weapon && weapon->drawn) {
                    g_redraw = Redraw{ .weapon = std::move(*weapon), .until = std::chrono::steady_clock::now() + REDRAW_TIMEOUT };
                }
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
                    if (on && !entry_points::installed()) {
                        return ActionResult::refused(common::text("player.hook.unavailable"));
                    }
                    return loadedPlayer() || !on ? turn(on) : noGame();
                },
            .check =
                [](const Params&) {
                    return entry_points::installed() ? std::string() : common::text("player.hook.unavailable");
                },
            .isOn =
                [=] {
                    return entry_points::hasPlayerResult(results.front().first);
                },
            .turnOff =
                [=] {
                    return turn(false);
                } };
    }

    /**
     * A value action's read while a player is loaded, empty otherwise, for its row.
     */
    std::function<std::optional<ValueSpec>()> readWithPlayer(std::function<ValueSpec(RE::PlayerCharacter&)> read)
    {
        return [read = std::move(read)]() -> std::optional<ValueSpec> {
            const auto p = loadedPlayer();
            return p ? std::optional(read(*p)) : std::nullopt;
        };
    }

    /**
     * A persistent value action with a float `value` in a range, set by a handler, and read for its row.
     */
    Action valueAction(const char* id, const float min, const float max, std::function<void(RE::PlayerCharacter&, float)> set, std::function<ValueSpec(RE::PlayerCharacter&)> read)
    {
        return { .id = id,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "value", .type = ParamType::Float } },
            .run =
                [=](const Params& params) {
                    const auto p = loadedPlayer();
                    if (!p) {
                        return noGame();
                    }
                    const float value = params.getFloat("value");
                    if (value < min || value > max) {
                        return outOfRange(id, min, max);
                    }
                    set(*p, value);
                    logger::info("Player: {} set to {}", id, value);
                    return valueSet(id, value);
                },
            .readValue = readWithPlayer(std::move(read)) };
    }

    /**
     * A current value up to its maximum, the maximum in the help line: "185 of 245".
     */
    ValueSpec ofMaximum(const float value, const float min, const float max)
    {
        return { .value = value, .min = min, .max = (std::max)(max, min), .detail = common::formatText("player.value.ofMax", value, max) };
    }

    /**
     * A multiple of the game's speed (100 is 1.00×), from 0.10× to the row's maximum, the game's 1.00× in the help line.
     */
    ValueSpec multiple(RE::PlayerCharacter& player, const RE::ActorValueInfo& info)
    {
        return { .value = player.GetActorValue(info) / PERCENT_SCALE,
            .min = MIN_MULT,
            .max = ROW_MAX_MULT,
            .step = 0.05f,
            .decimals = 2,
            .unit = "×",
            .detail = common::formatText("player.value.default", "1.00×") };
    }

    /**
     * A held setting's value before the mod changed it, else its value now: the game's, which a load puts back.
     */
    float settingDefault(const char* name)
    {
        for (const auto& [held, original] : g_settings->held()) {
            if (held == name) {
                return std::get<float>(original);
            }
        }
        return cheats_tools::game::floatSetting(name);
    }

    /**
     * How high a SPECIAL goes: 11 while `bSpecialCapAt11` in [Player] is on, else 99.
     */
    int specialCap()
    {
        return cheats_tools::g_config.specialCapAt11 ? SPECIAL_CAP : MAX_SPECIAL;
    }

    /**
     * A SPECIAL stat's action: its base value, from 1 to the cap, set as the console's setav does. Its row reaches a
     * base above the cap where the game has one.
     */
    Action specialAction(const char* id, const char* stat)
    {
        return { .id = id,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "value", .type = ParamType::Int } },
            .run =
                [=](const Params& params) {
                    const auto p = loadedPlayer();
                    if (!p) {
                        return noGame();
                    }
                    const int value = params.getInt("value");
                    if (value < 1 || value > specialCap()) {
                        return outOfRange(id, 1.0f, static_cast<float>(specialCap()));
                    }
                    p->SetBaseActorValue(*specialStat(stat), static_cast<float>(value));
                    logger::info("Player: {} set to {}", stat, value);
                    return valueSet(id, static_cast<float>(value));
                },
            .readValue = readWithPlayer([=](RE::PlayerCharacter& p) {
                const float base = p.GetBaseActorValue(*specialStat(stat));
                const int cap = specialCap();
                return ValueSpec{ .value = base,
                    .min = 1.0f,
                    .max = (std::max)(static_cast<float>(cap), base),
                    .detail = common::text(cap == SPECIAL_CAP ? "player.special.capped" : "player.special.uncapped") };
            }) };
    }

    /**
     * What the player carries and can carry, the more carry weight's default after it: "Carrying 112 of 410. (Default:
     * 0)". The inventory's weight is the one the game keeps (BGSInventoryList::cachedWeight at 0x70, CommonLibF4VR),
     * left out while it is unset.
     */
    std::string carryDetail(RE::PlayerCharacter& player)
    {
        const float total = player.GetActorValue(*actorValues().carryWeight);
        const auto defaultText = common::formatText("player.value.default", "0");
        if (player.inventoryList) {
            const RE::BSAutoReadLock lock{ player.inventoryList->rwLock };
            if (const float carried = player.inventoryList->cachedWeight; carried >= 0.0f) {
                return common::formatText("player.carryWeight.carrying", carried, total) + " " + defaultText;
            }
        }
        return defaultText;
    }

    /**
     * The equipped weapons the refills look at: each one's form, its ammo (the weapon itself for a grenade or mine),
     * its magazine as built, and where it is equipped. Read under the equipped items' lock (AIProcess::middleHigh's
     * equippedItems, as Items » Bulk adds reads the held weapon).
     */
    struct EquippedWeapon
    {
        RE::BGSEquipIndex equipIndex;
        RE::TESBoundObject* ammo = nullptr;
        int magazine = 0;
        bool thrown = false;
    };

    std::vector<EquippedWeapon> equippedWeapons(RE::PlayerCharacter& player)
    {
        std::vector<EquippedWeapon> weapons;
        const auto middleHigh = player.currentProcess ? player.currentProcess->middleHigh : nullptr;
        if (!middleHigh) {
            return weapons;
        }
        const RE::BSAutoLock lock{ middleHigh->equippedItemsLock };
        for (const auto& equipped : middleHigh->equippedItems) {
            const auto weapon = equipped.item.object ? equipped.item.object->As<RE::TESObjectWEAP>() : nullptr;
            if (!weapon) {
                continue;
            }
            if (weapon->weaponData.type == RE::WEAPON_TYPE::kGrenade || weapon->weaponData.type == RE::WEAPON_TYPE::kMine) {
                weapons.push_back({ .equipIndex = equipped.equipIndex, .ammo = weapon, .magazine = 1, .thrown = true });
                continue;
            }
            const auto [ammo, magazine] = cheats_tools::areas::items::weaponAmmo(*weapon, equipped.item.instanceData.get());
            if (ammo) {
                weapons.push_back({ .equipIndex = equipped.equipIndex, .ammo = ammo, .magazine = (std::max)(magazine, 1), .thrown = false });
            }
        }
        return weapons;
    }

    /**
     * Infinite ammo: each ammo, grenade or mine equipped is held at the count it had when first seen while the cheat
     * is on, and at least one magazine.
     */
    void refillAmmo(RE::PlayerCharacter& player, const std::vector<EquippedWeapon>& weapons)
    {
        for (const auto& weapon : weapons) {
            const auto have = player.GetInventoryObjectCount(weapon.ammo);
            const auto held = g_refills.ammoHeld.try_emplace(weapon.ammo, (std::max)(have, static_cast<std::uint32_t>(weapon.magazine))).first->second;
            if (have < held) {
                const auto after = cheats_tools::areas::items::addToPlayer(player, *weapon.ammo, held - have);
                logger::debug("Player: infinite ammo added {} of {:08X}: {} -> {}", held - have, weapon.ammo->GetFormID(), have, after);
            }
        }
    }

    /**
     * No reload: the rounds loaded in each weapon equipped set back to its magazine, as many as the player has.
     */
    void refillMagazine(RE::PlayerCharacter& player, const std::vector<EquippedWeapon>& weapons)
    {
        for (const auto& weapon : weapons) {
            if (weapon.thrown) {
                continue;
            }
            const auto have = player.GetInventoryObjectCount(weapon.ammo);
            const auto full = (std::min)(static_cast<std::uint32_t>(weapon.magazine), have);
            if (player.GetCurrentAmmoCount(weapon.equipIndex) < full) {
                player.SetCurrentAmmoCount(weapon.equipIndex, full);
            }
        }
    }

    json currentAndMax(RE::PlayerCharacter& player, const RE::ActorValueInfo* info)
    {
        return info ? json{ { "current", player.GetActorValue(*info) }, { "max", player.GetPermanentActorValue(*info) }, { "base", player.GetBaseActorValue(*info) } } : json();
    }
}

namespace cheats_tools::areas::player
{
    /**
     * Registers the Player area's actions. The cheats are temporary: god mode, immortality and no clip set the flags
     * the console's tgm, tim and tcl set (PlayerCharacter::SetGodMode and SetImmortal, TES::ToggleCollision); infinite
     * carry weight and no fall damage hold a game setting; infinite ammo, no reload, infinite AP and no radiation are
     * refilled each frame (`onFrameUpdate`); perfect stealth and, on flat, no spread set their entry points' results
     * through the hook (HOOK_CHEATS). The values are persistent: the game saves them, but for jump height, a
     * game setting a load puts back. Every setting is held in `settings`, the session tracker's.
     */
    void registerPlayerActions(ActionRegistry& registry, HeldSettings& settings)
    {
        g_settings = &settings;
        registry.add(flagCheat(
            GOD_MODE,
            &RE::PlayerCharacter::SetGodMode,
            [](RE::PlayerCharacter& p) {
                return p.IsGodMode();
            },
            FORCE_GOD_MODE_SETTING));
        registry.add(flagCheat(
            IMMORTAL,
            &RE::PlayerCharacter::SetImmortal,
            [](RE::PlayerCharacter& p) {
                return p.IsImmortal();
            },
            FORCE_IMMORTAL_SETTING));
        registry.add({ .id = NO_CLIP,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [](const Params& params) {
                    return loadedPlayer() ? setNoClip(params.getBool("on")) : noGame();
                },
            .isOn =
                [] {
                    return loadedPlayer() && RE::TES::IsCollisionDisabled();
                },
            .turnOff =
                [] {
                    return setNoClip(false);
                } });
        registry.add(refillCheat(NO_RADIATION, &Refills::noRadiation, [](RE::PlayerCharacter& p, const bool on) {
            g_refills.radsHeld = on ? p.GetActorValue(*actorValues().rads) : 0.0f;
        }));
        registry.add(refillCheat(INFINITE_AMMO, &Refills::infiniteAmmo, [](RE::PlayerCharacter&, bool) {
            g_refills.ammoHeld.clear();
        }));
        registry.add(refillCheat(NO_RELOAD, &Refills::noReload));
        registry.add(refillCheat(INFINITE_AP, &Refills::infiniteAP));
        registry.add(settingCheat(INFINITE_CARRY_WEIGHT, CARRY_WEIGHT_SETTING, INFINITE_CARRY_WEIGHT_BASE, true));
        registry.add(settingCheat(NO_FALL_DAMAGE, FALL_HEIGHT_SETTING, NO_FALL_DAMAGE_HEIGHT, false));
        for (const auto& cheat : HOOK_CHEATS) {
            registry.add(hookCheat(cheat.id, cheat.results, cheat.atEquip));
        }

        registry.add(valueAction(
            HEALTH,
            1.0f,
            1000000.0f,
            [](RE::PlayerCharacter& p, const float value) {
                const auto& health = *actorValues().health;
                setCurrent(p, health, (std::min)(value, p.GetPermanentActorValue(health)));
            },
            [](RE::PlayerCharacter& p) {
                const auto& health = *actorValues().health;
                return ofMaximum(p.GetActorValue(health), 1.0f, p.GetPermanentActorValue(health));
            }));
        registry.add(valueAction(
            AP,
            0.0f,
            1000000.0f,
            [](RE::PlayerCharacter& p, const float value) {
                const auto& ap = *actorValues().actionPoints;
                setCurrent(p, ap, (std::min)(value, p.GetPermanentActorValue(ap)));
            },
            [](RE::PlayerCharacter& p) {
                const auto& ap = *actorValues().actionPoints;
                return ofMaximum(p.GetActorValue(ap), 0.0f, p.GetPermanentActorValue(ap));
            }));
        registry.add(valueAction(
            RADIATION,
            0.0f,
            MAX_RADIATION,
            [](RE::PlayerCharacter& p, const float value) {
                setRads(p, value);
                g_refills.radsHeld = (std::min)(g_refills.radsHeld, value);
            },
            [](RE::PlayerCharacter& p) {
                return ValueSpec{ .value = p.GetActorValue(*actorValues().rads), .min = 0.0f, .max = MAX_RADIATION };
            }));
        registry.add({ .id = RESTORE, .actionClass = ActionClass::Persistent, .run = [](const Params&) {
                          const auto p = loadedPlayer();
                          if (!p) {
                              return noGame();
                          }
                          // radiation first: rads lower the health a restore reaches
                          setRads(*p, 0.0f);
                          p->RestoreFullHealthAndConditions();
                          const auto& ap = *actorValues().actionPoints;
                          setCurrent(*p, ap, p->GetPermanentActorValue(ap));
                          logger::info("Player: restored");
                          return ActionResult::done(common::text("player.restore.done"));
                      } });
        registry.add(valueAction(
            CARRY_WEIGHT_BONUS,
            -MAX_CARRY_WEIGHT_BONUS,
            MAX_CARRY_WEIGHT_BONUS,
            [](RE::PlayerCharacter& p, const float value) {
                const auto& carryWeight = *actorValues().carryWeight;
                p.ModActorValue(RE::ACTOR_VALUE_MODIFIER::kPermanent, carryWeight, value - p.GetModifier(RE::ACTOR_VALUE_MODIFIER::kPermanent, carryWeight));
            },
            [](RE::PlayerCharacter& p) {
                return ValueSpec{ .value = p.GetModifier(RE::ACTOR_VALUE_MODIFIER::kPermanent, *actorValues().carryWeight),
                    .min = 0.0f,
                    .max = ROW_MAX_CARRY_WEIGHT_BONUS,
                    .step = 10.0f,
                    .detail = carryDetail(p) };
            }));
        registry.add(valueAction(
            SPEED,
            MIN_MULT,
            MAX_MULT,
            [](RE::PlayerCharacter& p, const float value) {
                setThroughBase(p, *actorValues().speedMult, value * PERCENT_SCALE);
            },
            [](RE::PlayerCharacter& p) {
                return multiple(p, *actorValues().speedMult);
            }));
        registry.add(valueAction(
            ANIMATION_SPEED,
            MIN_MULT,
            MAX_MULT,
            [](RE::PlayerCharacter& p, const float value) {
                setThroughBase(p, *actorValues().animationMult, value * PERCENT_SCALE);
            },
            [](RE::PlayerCharacter& p) {
                return multiple(p, *actorValues().animationMult);
            }));
        registry.add(valueAction(
            JUMP_HEIGHT,
            MIN_JUMP_HEIGHT,
            MAX_JUMP_HEIGHT,
            [](RE::PlayerCharacter&, const float value) {
                holdSetting(JUMP_HEIGHT_SETTING, value);
            },
            [](RE::PlayerCharacter&) {
                return ValueSpec{ .value = cheats_tools::game::floatSetting(JUMP_HEIGHT_SETTING),
                    .min = MIN_JUMP_HEIGHT,
                    .max = ROW_MAX_JUMP_HEIGHT,
                    .step = 10.0f,
                    .detail = common::formatText("player.value.default", std::format("{:.0f}", settingDefault(JUMP_HEIGHT_SETTING))) };
            }));

        for (std::size_t stat = 0; stat < SPECIAL_STATS.size(); ++stat) {
            registry.add(specialAction(SPECIAL_IDS[stat], SPECIAL_STATS[stat]));
        }
        Action level{ .id = LEVEL, .actionClass = ActionClass::Persistent, .params = { { .name = "value", .type = ParamType::Int } }, .run = [](const Params& params) {
                         const auto p = loadedPlayer();
                         if (!p) {
                             return noGame();
                         }
                         const int value = params.getInt("value");
                         if (value < 1 || value > MAX_LEVEL) {
                             return outOfRange(LEVEL, 1.0f, static_cast<float>(MAX_LEVEL));
                         }
                         // the game's own level-up, as the console's setlevel: it only raises the level, with the perk points,
                         // health and experience of each level it passes
                         if (value < p->GetLevel()) {
                             return ActionResult::refused(common::formatText("player.level.lower", p->GetLevel()));
                         }
                         p->RaiseLevelTo(static_cast<std::uint32_t>(value));
                         logger::info("Player: level set to {}, now {}", value, p->GetLevel());
                         auto result = ActionResult::done(common::formatText("player.level.done", p->GetLevel()));
                         result.data = { { "level", static_cast<int>(p->GetLevel()) } };
                         return result;
                     } };
        // the track starts at the level now, as the level only goes up
        level.readValue = readWithPlayer([](RE::PlayerCharacter& p) {
            const auto now = static_cast<float>(p.GetLevel());
            return ValueSpec{ .value = now, .min = now, .max = (std::max)(static_cast<float>(ROW_MAX_LEVEL), now) };
        });
        registry.add(std::move(level));
        registry.add({ .id = ADD_XP, .actionClass = ActionClass::Persistent, .params = { { .name = "count", .type = ParamType::Int } }, .run = [](const Params& params) {
                          const auto p = loadedPlayer();
                          if (!p) {
                              return noGame();
                          }
                          const int count = params.getInt("count");
                          if (count < 1 || count > MAX_XP) {
                              return outOfRange(ADD_XP, 1.0f, static_cast<float>(MAX_XP));
                          }
                          // direct: the amount as given, with no bonus from Intelligence or perks, as Game.RewardPlayerXP's abDirect
                          p->RewardExperience(static_cast<float>(count), true, nullptr, nullptr);
                          logger::info("Player: {} XP given", count);
                          auto result = ActionResult::done(common::formatText("player.addXP.done", count));
                          result.data = { { "count", count } };
                          return result;
                      } });
        registry.add({ .id = ADD_PERK_POINTS, .actionClass = ActionClass::Persistent, .params = { { .name = "count", .type = ParamType::Int } }, .run = [](const Params& params) {
                          const auto p = loadedPlayer();
                          if (!p) {
                              return noGame();
                          }
                          const int count = params.getInt("count");
                          if (count < 1 || count > MAX_PERK_POINTS) {
                              return outOfRange(ADD_PERK_POINTS, 1.0f, static_cast<float>(MAX_PERK_POINTS));
                          }
                          const int points = (std::min)(static_cast<int>(static_cast<std::uint8_t>(p->perkCount)) + count, MAX_PERK_POINTS);
                          p->SetPerkCount(static_cast<std::uint8_t>(points));
                          logger::info("Player: {} perk points added, {} to spend", count, points);
                          auto result = ActionResult::done(common::pluralText("player.addPerkPoints.done", count, count, points));
                          result.data = { { "perkPoints", points } };
                          return result;
                      } });
    }

    /**
     * Each frame while the player is loaded: a weapon a hook cheat equipped again drawn again, and the cheats the DLL
     * refills. Infinite AP leaves AP to god mode, which has its own.
     */
    void onFrameUpdate()
    {
        const auto p = loadedPlayer();
        if (p && g_redraw) {
            if (cheats_tools::areas::items::drawnAgain(g_redraw->weapon.drawn, g_redraw->weapon.name, g_redraw->ask) || std::chrono::steady_clock::now() > g_redraw->until) {
                g_redraw.reset();
            }
        }
        if (!p || !(g_refills.infiniteAmmo || g_refills.noReload || g_refills.infiniteAP || g_refills.noRadiation)) {
            return;
        }
        if (g_refills.infiniteAmmo || g_refills.noReload) {
            const auto weapons = equippedWeapons(*p);
            if (g_refills.infiniteAmmo) {
                refillAmmo(*p, weapons);
            }
            if (g_refills.noReload) {
                refillMagazine(*p, weapons);
            }
        }
        if (g_refills.infiniteAP && !p->IsGodMode()) {
            const auto& ap = *actorValues().actionPoints;
            if (const float max = p->GetPermanentActorValue(ap); p->GetActorValue(ap) < max) {
                setCurrent(*p, ap, max);
            }
        }
        if (g_refills.noRadiation) {
            if (p->GetActorValue(*actorValues().rads) > g_refills.radsHeld) {
                setRads(*p, g_refills.radsHeld);
            }
        }
    }

    /**
     * On a new game and each save load: every cheat off, as a load starts without them; the session tracker has put the
     * settings back. God mode, immortality and no clip are cleared whoever set them, as the game keeps them across a load.
     */
    void onSessionLoaded()
    {
        RE::PlayerCharacter::SetGodMode(false);
        RE::PlayerCharacter::SetImmortal(false);
        if (RE::TES::IsCollisionDisabled()) {
            RE::TES::GetSingleton()->ToggleCollision();
        }
        g_refills = {};
        g_redraw.reset();
        for (const auto& cheat : HOOK_CHEATS) {
            for (const auto& [entryPoint, value] : cheat.results) {
                entry_points::clearPlayerResult(entryPoint);
            }
        }
    }

    /**
     * Every cheat and value at once, for devbench's `player`: a script checks a change against it.
     */
    json readPlayer()
    {
        const auto p = loadedPlayer();
        if (!p) {
            return { { "loaded", false } };
        }
        auto& values = actorValues();
        json special = json::object();
        for (const auto stat : SPECIAL_STATS) {
            special[stat] = currentAndMax(*p, specialStat(stat));
        }
        json held = json::object();
        for (const auto& [name, original] : g_settings->held()) {
            held[name] = std::visit(
                [](auto value) {
                    return json(value);
                },
                original);
        }
        return { { "loaded", true },
            { "survival", developer::isSurvival() },
            { "cheats",
                { { "godMode", p->IsGodMode() },
                    { "immortal", p->IsImmortal() },
                    { "noClip", RE::TES::IsCollisionDisabled() },
                    { "infiniteAmmo", g_refills.infiniteAmmo },
                    { "noReload", g_refills.noReload },
                    { "infiniteAP", g_refills.infiniteAP },
                    { "noRadiation", g_refills.noRadiation },
                    { "infiniteCarryWeight", g_settings->isHeld(CARRY_WEIGHT_SETTING) },
                    { "noFallDamage", g_settings->isHeld(FALL_HEIGHT_SETTING) },
                    { "noSpread", entry_points::hasPlayerResult(ENTRY_POINT::kModConeOfFireMult) },
                    { "perfectStealth", entry_points::hasPlayerResult(ENTRY_POINT::kSetUndetectable) } } },
            { "health", currentAndMax(*p, values.health) },
            { "ap", currentAndMax(*p, values.actionPoints) },
            { "rads", currentAndMax(*p, values.rads) },
            { "carryWeight",
                { { "total", p->GetActorValue(*values.carryWeight) },
                    { "bonus", p->GetModifier(RE::ACTOR_VALUE_MODIFIER::kPermanent, *values.carryWeight) },
                    { "baseSetting", cheats_tools::game::floatSetting(CARRY_WEIGHT_SETTING) } } },
            { "speedMult", currentAndMax(*p, values.speedMult) },
            { "animationMult", currentAndMax(*p, values.animationMult) },
            { "jumpHeight", cheats_tools::game::floatSetting(JUMP_HEIGHT_SETTING) },
            { "fallHeight", cheats_tools::game::floatSetting(FALL_HEIGHT_SETTING) },
            { "special", special },
            { "level", p->GetLevel() },
            { "xp", p->GetActorValue(*values.experience) },
            { "perkPoints", static_cast<int>(static_cast<std::uint8_t>(p->perkCount)) },
            { "heldSettings", held } };
    }
}
