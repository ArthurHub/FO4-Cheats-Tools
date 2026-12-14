#include "PlayerActions.h"
#include "GameplayCheats.h"
#include "PowerArmorCheats.h"
#include "WeaponActions.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstring>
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
#include "items/GameText.h"
#include "tool/QueryArgs.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using namespace cheats_tools::areas::player;
    namespace entry_points = cheats_tools::game::entry_points;
    using cheats_tools::player::HookCheat;
    using cheats_tools::player::Magnitudes;

#ifdef ENABLE_FALLOUT_VR
    constexpr bool IS_VR = true;
#else
    constexpr bool IS_VR = false;
#endif

    // the hook's cheats this game has: VR leaves out no spread
    const std::vector<const HookCheat*> HOOK_CHEATS = cheats_tools::player::hookCheatsFor(IS_VR);

    // the magnitudes the hook's results were last set with, to set them again as the config changes
    Magnitudes g_appliedMagnitudes;

    // the game settings the cheats hold, and the value each holds (the game's: fAVDCarryWeightBase 200,
    // fJumpFallHeightMin 600); the VR settings that make the engine keep god mode and immortality in Survival
    constexpr auto CARRY_WEIGHT_SETTING = "fAVDCarryWeightBase";
    constexpr float INFINITE_CARRY_WEIGHT_BASE = 999999.0f;
    constexpr auto FALL_HEIGHT_SETTING = "fJumpFallHeightMin";
    constexpr float NO_FALL_DAMAGE_HEIGHT = 1000000.0f;
    constexpr auto JUMP_HEIGHT_SETTING = "fJumpHeightMin";
    // a fast travel passes the time its distance takes at the player's speed times fFastTravelSpeedMult (1): held at
    // this, a fast travel passes none (checked in game, on flat 1.11.240: 48 game minutes at 1, none at 1000)
    constexpr auto FAST_TRAVEL_SPEED_SETTING = "fFastTravelSpeedMult";
    constexpr float NO_FAST_TRAVEL_TIME_SPEED = 100000.0f;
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
     * A chance the game keeps in a vanilla global of Fallout4.esm, shown as a percentage over stops of 10; `scale` is
     * the global's value of 100%, `defaultPercent` the plugin's value.
     */
    struct Chance
    {
        std::uint32_t formId;
        float scale;
        float minPercent;
        float defaultPercent;
    };

    // holdupPacifyChanceGlobal, a percent (40 in the plugin); VATSStrangerOdds, a fraction (0.10): the globals Cheat
    // Terminal's chance menus set, and the game saves (checked in game)
    constexpr Chance PACIFY{ .formId = 0x00249AD9, .scale = 100.0f, .minPercent = 20.0f, .defaultPercent = 40.0f };
    constexpr Chance STRANGER{ .formId = 0x001D4AA1, .scale = 1.0f, .minPercent = 10.0f, .defaultPercent = 10.0f };
    constexpr float CHANCE_STOP = 10.0f;
    constexpr float MAX_CHANCE = 100.0f;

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

    /**
     * The flags the console sets too that the mod turned on, set by a switch's on and cleared by its off, so a load
     * takes back only the mod's own. The module keeps them, as the session tracker forgets what was on before a load.
     */
    struct OwnFlags
    {
        bool godMode = false;
        bool immortal = false;
        bool noClip = false;
    };

    // the session tracker's held settings, given at registration
    HeldSettings* g_settings = nullptr;
    Refills g_refills;
    std::optional<Redraw> g_redraw;
    OwnFlags g_ownFlags;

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
     * such setting (`forceSetting` null): there the flag alone is set. `own` keeps whether the mod turned it on.
     */
    Action flagCheat(const char* id, void (*setFlag)(bool), bool (*isSet)(RE::PlayerCharacter&), const char* forceSetting, bool* own)
    {
        auto turn = [=](const bool on) {
            setFlag(on);
            *own = on;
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
        g_ownFlags.noClip = on;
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
     * The magnitudes the config has now, each on one of its row's stops.
     */
    Magnitudes magnitudesNow()
    {
        const auto& config = cheats_tools::g_config;
        return { .chemDuration = config.chemDuration, .storedCriticals = config.storedCriticals };
    }

    entry_points::EntryPoint entryPointOf(const cheats_tools::player::HookResult& result)
    {
        return static_cast<entry_points::EntryPoint>(result.entryPoint);
    }

    bool isHookCheatOn(const HookCheat& cheat)
    {
        return entry_points::hasPlayerResult(entryPointOf(cheat.results.front()));
    }

    /**
     * Sets a hook cheat's results for the player, each its value or its magnitude's, with how it meets the game's and
     * when it applies.
     */
    void setResults(const HookCheat& cheat, const Magnitudes& magnitudes)
    {
        for (const auto& result : cheat.results) {
            entry_points::setPlayerResult(entryPointOf(result), cheats_tools::player::resultValue(result, magnitudes), result.mode, result.condition);
        }
    }

    // the player's PerkEntryUpdatedEvent handler's own load of kModVATSCriticalCount (mov ecx, 0x6E), within its first
    // bytes in VR and flat 1.10.163, 1.10.984 and 1.11.240
    constexpr std::array<std::uint8_t, 5> LOADS_CRITICAL_COUNT{ 0xB9, 0x6E, 0x00, 0x00, 0x00 };
    constexpr std::size_t HANDLER_SEARCHED = 0x30;
    // __except's filter: EXCEPTION_EXECUTE_HANDLER
    constexpr int EXECUTE_HANDLER = 1;

    /**
     * Whether the function at a vtable's index 1 loads kModVATSCriticalCount in its first bytes, false where it does not or
     * the memory cannot be read. No C++ object here, as SEH needs.
     */
    bool handlerLoadsCriticalCount(const void* subobject)
    {
        __try {
            const auto vtable = *static_cast<const std::uint8_t* const* const*>(subobject);
            const auto code = vtable[1];
            for (std::size_t at = 0; at + LOADS_CRITICAL_COUNT.size() <= HANDLER_SEARCHED; ++at) {
                if (std::memcmp(code + at, LOADS_CRITICAL_COUNT.data(), LOADS_CRITICAL_COUNT.size()) == 0) {
                    return true;
                }
            }
            return false;
        } __except (EXECUTE_HANDLER) {
            return false;
        }
    }

    /**
     * Has the player read again what it keeps from its perk entries, as the game does when they change: its
     * PerkEntryUpdatedEvent handler reads kModVATSCriticalCount and keeps the stored criticals' count, and never reads the
     * event (VR 0x140F2AE70; flat 1.10.163 0x140EBC580, 1.10.984 0x140CF3E00, 1.11.240 0x140D79E40), so it is called
     * with an empty one. Skipped, logged, where the handler's code does not load that entry point.
     */
    void rereadPerkEntries(RE::PlayerCharacter& player)
    {
        using Event = RE::PerkValueEvents::PerkEntryUpdatedEvent;
        auto& sink = static_cast<RE::BSTEventSink<Event>&>(player);
        if (!handlerLoadsCriticalCount(&sink)) {
            logger::warn("Player: the perk entry handler is not as expected; the stored criticals change at the next perk change");
            return;
        }
        sink.ProcessEvent(Event{}, nullptr);
    }

    /**
     * A cheat through the perk entry-point hook: while on, each of its entry points gives the player the result set
     * here, whatever the perks give. The first turn on installs the hook; refused, saying why, where it cannot go in;
     * turning it off always works.
     * An entry point the game reads as it equips a weapon and keeps (`atEquip`: the aim model's cone of fire) takes the
     * change only at the next equip, so turning the cheat on or off equips the held weapon again, drawn again by
     * `onFrameUpdate` where it was drawn; one it reads as the player's perk entries change (`atPerkUpdate`: the stored
     * criticals) has the player read them again.
     */
    Action hookCheat(const HookCheat& cheat)
    {
        const std::string id(cheat.id);
        auto turn = [&cheat, id](const bool on) {
            if (on) {
                setResults(cheat, magnitudesNow());
            } else {
                for (const auto& result : cheat.results) {
                    entry_points::clearPlayerResult(entryPointOf(result));
                }
            }
            if (const auto p = loadedPlayer(); p && cheat.atPerkUpdate) {
                rereadPerkEntries(*p);
            }
            if (const auto p = loadedPlayer(); p && cheat.atEquip) {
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
                    if (on && !loadedPlayer()) {
                        return noGame();
                    }
                    if (on && !entry_points::install()) {
                        return ActionResult::refused(common::text("player.hook.unavailable"));
                    }
                    return turn(on);
                },
            .check =
                [](const Params&) {
                    return entry_points::whyNotInstall().empty() ? std::string() : common::text("player.hook.unavailable");
                },
            .isOn =
                [&cheat] {
                    return isHookCheatOn(cheat);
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
     * A hook cheat's magnitude as a value row over its stops, kept in the config (`save`) and given to the cheat on the
     * next frame; `read` is its value now, `text` its box's text, and the help line has its default.
     */
    template <std::size_t N>
    Action magnitudeAction(const char* id, const std::array<int, N>& stops, const int defaultValue, std::function<void(int)> save, std::function<int()> read,
        std::function<std::string(int)> text)
    {
        return { .id = id,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "value", .type = ParamType::Int } },
            .run =
                [=](const Params& params) {
                    const int value = params.getInt("value");
                    if (value < stops.front() || value > stops.back()) {
                        return outOfRange(id, static_cast<float>(stops.front()), static_cast<float>(stops.back()));
                    }
                    save(value);
                    logger::info("Player: {} set to {}", id, read());
                    return valueSet(id, static_cast<float>(read()));
                },
            .readValue =
                [=] {
                    std::vector<float> stopValues(stops.begin(), stops.end());
                    return std::optional(ValueSpec{ .value = static_cast<float>(read()),
                        .min = static_cast<float>(stops.front()),
                        .max = static_cast<float>(stops.back()),
                        .detail = common::formatText("player.value.default", text(defaultValue)),
                        .stops = std::move(stopValues),
                        .text = [text](const float value) {
                            return text(static_cast<int>(std::lround(value)));
                        } });
                } };
    }

    /**
     * A chance as a value action of a percentage, its global written in its own scale. The row's stops run from the
     * chance's least to 100 by tens; a value off them (set by another mod) shows at the nearest.
     */
    Action chanceAction(const char* id, const Chance& chance)
    {
        auto global = [formId = chance.formId] {
            return RE::TESForm::GetFormByID<RE::TESGlobal>(formId);
        };
        auto percentText = [](const float value) {
            return common::formatText("player.percent", static_cast<int>(std::lround(value)));
        };
        Action action = valueAction(
            id,
            chance.minPercent,
            MAX_CHANCE,
            [=](RE::PlayerCharacter&, const float percent) {
                if (const auto g = global()) {
                    g->value = percent / PERCENT_SCALE * chance.scale;
                }
            },
            [=](RE::PlayerCharacter&) {
                const auto g = global();
                std::vector<float> stops;
                for (float stop = chance.minPercent; stop <= MAX_CHANCE; stop += CHANCE_STOP) {
                    stops.push_back(stop);
                }
                const float percent = g ? g->value / chance.scale * PERCENT_SCALE : chance.defaultPercent;
                return ValueSpec{ .value = std::clamp(percent, chance.minPercent, MAX_CHANCE),
                    .min = chance.minPercent,
                    .max = MAX_CHANCE,
                    .detail = common::formatText("player.value.default", percentText(chance.defaultPercent)),
                    .stops = std::move(stops),
                    .text = percentText,
                    .enabled = g != nullptr };
            });
        return action;
    }

    /**
     * A chance's global for devbench: its raw value, null where it is missing.
     */
    json readChanceGlobal(const Chance& chance)
    {
        const auto global = RE::TESForm::GetFormByID<RE::TESGlobal>(chance.formId);
        return global ? json(global->value) : json();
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
     * 0)". The inventory's weight is the one the game keeps (BGSInventoryList::cachedWeight at 0x70, FO4-CommonLib),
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
     * refilled each frame (`onFrameUpdate`); the hook's cheats (player/HookCheats, VR without no spread) set their entry
     * points' results through it. The values are persistent: the game saves them, but for jump height, a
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
            FORCE_GOD_MODE_SETTING,
            &g_ownFlags.godMode));
        registry.add(flagCheat(
            IMMORTAL,
            &RE::PlayerCharacter::SetImmortal,
            [](RE::PlayerCharacter& p) {
                return p.IsImmortal();
            },
            FORCE_IMMORTAL_SETTING,
            &g_ownFlags.immortal));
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
        registry.add(settingCheat(NO_FAST_TRAVEL_TIME, FAST_TRAVEL_SPEED_SETTING, NO_FAST_TRAVEL_TIME_SPEED, false));
        for (const auto cheat : HOOK_CHEATS) {
            registry.add(hookCheat(*cheat));
        }
        registry.add(magnitudeAction(
            CHEM_DURATION,
            cheats_tools::player::CHEM_DURATION_STOPS,
            cheats_tools::player::CHEM_DURATION_DEFAULT,
            [](const int times) {
                cheats_tools::g_config.saveChemDuration(times);
            },
            [] {
                return cheats_tools::g_config.chemDuration.load();
            },
            [](const int times) {
                return common::formatText("player.times", times);
            }));
        registry.add(magnitudeAction(
            STORED_CRITICALS,
            cheats_tools::player::STORED_CRITICALS_STOPS,
            cheats_tools::player::STORED_CRITICALS_DEFAULT,
            [](const int count) {
                cheats_tools::g_config.saveStoredCriticals(count);
            },
            [] {
                return cheats_tools::g_config.storedCriticals.load();
            },
            [](const int count) {
                return std::to_string(count);
            }));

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

        registry.add(chanceAction(PACIFY_CHANCE, PACIFY));
        registry.add(chanceAction(STRANGER_CHANCE, STRANGER));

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
     * Each frame while the player is loaded: a magnitude the config changed given to its hook cheat while on, a weapon
     * a hook cheat equipped again drawn again, and the cheats the DLL refills. Infinite AP leaves AP to god mode, which
     * has its own.
     */
    void onFrameUpdate()
    {
        if (const auto magnitudes = magnitudesNow();
            magnitudes.chemDuration != g_appliedMagnitudes.chemDuration || magnitudes.storedCriticals != g_appliedMagnitudes.storedCriticals) {
            for (const auto cheat : HOOK_CHEATS) {
                if (isHookCheatOn(*cheat)) {
                    setResults(*cheat, magnitudes);
                    if (const auto p = loadedPlayer(); p && cheat->atPerkUpdate) {
                        rereadPerkEntries(*p);
                    }
                }
            }
            g_appliedMagnitudes = magnitudes;
        }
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
     * settings back. God mode, immortality and no clip are turned off only where the mod turned them on: the game keeps
     * them across a load, so the console's tgm, tim and tcl stay. A stored criticals' count a hook cheat raised is read
     * again from the perks.
     */
    void onSessionLoaded()
    {
        if (std::exchange(g_ownFlags.godMode, false)) {
            RE::PlayerCharacter::SetGodMode(false);
            logger::info("Player: {} off at a load", GOD_MODE);
        }
        if (std::exchange(g_ownFlags.immortal, false)) {
            RE::PlayerCharacter::SetImmortal(false);
            logger::info("Player: {} off at a load", IMMORTAL);
        }
        if (std::exchange(g_ownFlags.noClip, false) && RE::TES::IsCollisionDisabled()) {
            RE::TES::GetSingleton()->ToggleCollision();
            logger::info("Player: {} off at a load", NO_CLIP);
        }
        g_refills = {};
        g_redraw.reset();
        bool perkEntriesChanged = false;
        for (const auto cheat : HOOK_CHEATS) {
            perkEntriesChanged = perkEntriesChanged || (cheat->atPerkUpdate && isHookCheatOn(*cheat));
            for (const auto& result : cheat->results) {
                entry_points::clearPlayerResult(entryPointOf(result));
            }
        }
        if (const auto p = loadedPlayer(); p && perkEntriesChanged) {
            rereadPerkEntries(*p);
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
        json cheats{ { "godMode", p->IsGodMode() },
            { "immortal", p->IsImmortal() },
            { "noClip", RE::TES::IsCollisionDisabled() },
            { "infiniteAmmo", g_refills.infiniteAmmo },
            { "noReload", g_refills.noReload },
            { "infiniteAP", g_refills.infiniteAP },
            { "noRadiation", g_refills.noRadiation },
            { "infiniteCarryWeight", g_settings->isHeld(CARRY_WEIGHT_SETTING) },
            { "noFallDamage", g_settings->isHeld(FALL_HEIGHT_SETTING) } };
        // each hook cheat by its id without "player."
        for (const auto cheat : HOOK_CHEATS) {
            cheats[std::string(cheat->id.substr(cheat->id.find('.') + 1))] = isHookCheatOn(*cheat);
        }
        addWeaponCheats(cheats);
        addPowerArmorCheats(cheats);
        addGameplayCheats(cheats);
        const auto magnitudes = magnitudesNow();
        return { { "loaded", true },
            { "survival", developer::isSurvival() },
            { "cheats", cheats },
            { "magnitudes", { { "chemDuration", magnitudes.chemDuration }, { "storedCriticals", magnitudes.storedCriticals } } },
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
            { "chances", { { "pacify", readChanceGlobal(PACIFY) }, { "stranger", readChanceGlobal(STRANGER) } } },
            { "fallHeight", cheats_tools::game::floatSetting(FALL_HEIGHT_SETTING) },
            { "special", special },
            { "level", p->GetLevel() },
            { "xp", p->GetActorValue(*values.experience) },
            { "perkPoints", static_cast<int>(static_cast<std::uint8_t>(p->perkCount)) },
            { "heldSettings", held },
            { "heldWeapon", readHeldWeapon() },
            { "powerArmor", readPowerArmor() },
            { "gameplay", readGameplay() } };
    }

    /**
     * The player's active effects, for devbench's `effects`, those whose spell's name has `query` (any case): each its
     * spell and effect, its effect item's duration, and its elapsed seconds, duration and magnitude (seen in the game on
     * VR: Jet's 10 s duration, the elapsed seconds counting up).
     */
    json readActiveEffects(const json& args)
    {
        const auto p = loadedPlayer();
        if (!p) {
            return { { "loaded", false } };
        }
        const auto query = cheats_tools::tool::textArg(args, "query", "");
        const auto lower = [](std::string text) {
            std::ranges::transform(text, text.begin(), [](const unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            return text;
        };
        const auto wanted = lower(query);
        json effects = json::array();
        const auto list = static_cast<RE::MagicTarget*>(p)->GetActiveEffectList();
        if (!list) {
            return { { "loaded", true }, { "effects", effects } };
        }
        for (const auto& pointer : list->data) {
            const auto effect = pointer.get();
            if (!effect) {
                continue;
            }
            const auto spell = effect->spell;
            const auto spellName = spell ? cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*spell, false)) : std::string();
            if (!wanted.empty() && !lower(spellName).contains(wanted)) {
                continue;
            }
            const auto setting = effect->effect ? effect->effect->effectSetting : nullptr;
            effects.push_back({ { "spell", spell ? std::format("{:08X}", spell->GetFormID()) : "" },
                { "spellName", spellName },
                { "effect", setting ? std::format("{:08X}", setting->GetFormID()) : "" },
                { "effectName", setting ? cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*setting, false)) : "" },
                { "itemDuration", effect->effect ? effect->effect->data.duration : 0 },
                { "elapsedSeconds", effect->elapsedSeconds },
                { "duration", effect->duration },
                { "magnitude", effect->magnitude } });
        }
        return { { "loaded", true }, { "effects", effects } };
    }
}
