#include "GameplayCheats.h"

#include <array>
#include <format>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

#include "areas/developer/SessionActions.h"
#include "areas/items/Inventory.h"
#include "core/common/CommonUtils.h"
#include "core/common/Texts.h"
#include "core/game/GameUtils.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::player::ALWAYS_LEGENDARY;
    using cheats_tools::areas::player::INFINITE_ITEMS;
    using cheats_tools::areas::player::INSTANT_TERMINALS;
    using cheats_tools::areas::player::NO_SURVIVAL_NEEDS;

    /**
     * A vanilla global a cheat holds, and the value it holds it at.
     */
    struct CheatGlobal
    {
        std::uint32_t formId;
        float value;
    };

    // Fallout4.esm's globals Cheat Terminal's always legendary perk fragment sets (PRKF_CheatTerminal_AlwaysLeg):
    // ChanceLegendary, LL_EpicChance_Standard, LL_EpicChance_VendorBase and LL_EpicChance_Armor_Boss to 100, and
    // LL_ChanceNone_PowerArmorMod to 0.
    // ChanceLegendary (0 in Fallout4.esm) is the legendary chance (LTPC) of the leveled NPCs with a legendary template
    // (LTPT, as LvlRaiderMixed). At 100 about one spawn in six turns legendary (4 of 25 checked in game, 0 of 10 at 0),
    // not every one, and none below level 14, where the templates (LCharRaiderLegendary) still give plain NPCs.
    constexpr std::array<CheatGlobal, 5> LEGENDARY_GLOBALS{
        { { 0x0016556E, 100.0f }, { 0x0003F1E4, 100.0f }, { 0x00240102, 100.0f }, { 0x00247555, 100.0f }, { 0x00154ACF, 0.0f } }
    };

    // Fallout4.esm's rules Survival's manager (HC_Manager, Hardcore:HC_ManagerScript) gives hunger, thirst and sleep
    // effects by: HC_Rule_SustenanceEffects and HC_Rule_SleepEffects, 1 in a Survival save, which a load sets again.
    // At 0 no new hunger, thirst or tiredness comes (checked in game); one the player has already stays, so the cheat
    // cures it as it turns on.
    constexpr std::array<CheatGlobal, 2> SURVIVAL_NEEDS_GLOBALS{ { { 0x00000854, 0.0f }, { 0x00000812, 0.0f } } };

    // Survival's manager quest, and what curing the needs takes. A stage (Hungry, Tired...) is a potion whose effects
    // last while the player's actor value for that need is at its tier, so it goes as the value does: hunger and thirst
    // through the manager's own functions, which set the value from its food and drink pools and so keep them in step
    // (a value set alone comes back from a stale pool), sleep, which has no pool, by its value (HC_SleepEffect, Rested
    // 1), and the action points the needs took (Fatigue, as the manager's ClearFatigue restores it).
    constexpr std::uint32_t HC_MANAGER_QUEST = 0x0000080E;
    constexpr float CURE_FOOD = 9999.0f;
    // the manager clamps a drink to MaxDrinkValue (167), and Severely Dehydrated is 180 below Hydrated: two drinks
    constexpr std::int32_t CURE_DRINK = 167;
    constexpr int CURE_DRINKS = 2;
    constexpr std::uint32_t HC_SLEEP_EFFECT = 0x00000828;
    constexpr float SLEEP_RESTED = 1.0f;
    constexpr std::uint32_t FATIGUE = 0x0000034F;
    constexpr float FATIGUE_RESTORE = 1000.0f;

    /**
     * A global a cheat holds now, and its value from before.
     */
    struct HeldGlobal
    {
        RE::TESGlobal* global;
        float held;
        float original;
    };

    /**
     * The globals one cheat changes, as the steps of its hold: set while the cheat's change is made, each one's value
     * from before kept until it is put back.
     */
    class CheatGlobals
    {
    public:
        explicit CheatGlobals(std::span<const CheatGlobal> globals)
            : _globals(globals)
        {}

        /**
         * Sets the globals to the cheat's values, keeping each one's value from before.
         */
        void set()
        {
            if (_held.empty()) {
                for (const auto& [formId, value] : _globals) {
                    if (const auto global = RE::TESForm::GetFormByID<RE::TESGlobal>(formId)) {
                        _held.push_back({ .global = global, .held = value, .original = global->value });
                    }
                }
            }
            for (const auto& held : _held) {
                held.global->value = held.held;
            }
        }

        /**
         * Puts each global back to its value from before and forgets them, as the cheat goes off or a save starts.
         */
        void putBack()
        {
            for (const auto& held : _held) {
                held.global->value = held.original;
            }
            _held.clear();
        }

        /**
         * After a load: a global still at the value the cheat held it at is put back, as one the load gave no value of
         * its own keeps the one in memory; then forgotten.
         */
        void putBackAfterLoad()
        {
            for (const auto& held : _held) {
                if (common::fEqual(held.global->value, held.held)) {
                    held.global->value = held.original;
                }
            }
            _held.clear();
        }

        /**
         * For devbench: each global's form ID, editor ID and value now, with its value from before while set.
         */
        [[nodiscard]] json read() const
        {
            json globals = json::array();
            for (const auto& [formId, value] : _globals) {
                const auto global = RE::TESForm::GetFormByID<RE::TESGlobal>(formId);
                json entry{ { "formId", std::format("{:08X}", formId) },
                    { "name", global ? global->formEditorID.c_str() : "" },
                    { "value", global ? json(global->value) : json() } };
                for (const auto& held : _held) {
                    if (held.global == global) {
                        entry["original"] = held.original;
                    }
                }
                globals.push_back(entry);
            }
            return globals;
        }

    private:
        std::span<const CheatGlobal> _globals;
        std::vector<HeldGlobal> _held;
    };

    /**
     * What the last terminal Instant terminals unlocked: its name and form ID.
     */
    struct UnlockedTerminal
    {
        std::string name;
        std::uint32_t formId = 0;
    };

    CheatHolds* g_holds = nullptr;
    bool g_infiniteItems = false;
    bool g_instantTerminals = false;
    CheatGlobals g_legendaryGlobals{ LEGENDARY_GLOBALS };
    CheatGlobals g_survivalNeedsGlobals{ SURVIVAL_NEEDS_GLOBALS };
    int g_itemsGiven = 0;
    std::optional<UnlockedTerminal> g_lastTerminal;

    // what the equip sink saw, for the next frame: the aid items the player used
    std::mutex g_eventsLock;
    std::vector<std::uint32_t> g_usedItems;

    RE::PlayerCharacter* loadedPlayer()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? player : nullptr;
    }

    /**
     * Unlocks a locked terminal, as a hacked one is.
     */
    void unlockTerminal(RE::TESObjectREFR& terminal)
    {
        const auto lock = terminal.GetLock();
        if (!lock || lock->GetLockLevel(&terminal) == RE::LOCK_LEVEL::kUnlocked) {
            return;
        }
        lock->SetLocked(false);
        terminal.AddLockChange();
        g_lastTerminal = UnlockedTerminal{ .name = terminal.GetDisplayFullName() ? terminal.GetDisplayFullName() : "", .formId = terminal.GetFormID() };
        logger::info("Player: terminal {:08X} unlocked", terminal.GetFormID());
    }

    /**
     * The game's events the cheats act on. An aid item the player uses is kept for the next frame, as the game is
     * still in the middle of the use. A terminal the player activates is unlocked at once: the game sends the event
     * from TESObjectREFR::ActivateRef before it calls the base object's Activate (VR 0x3F4A60 sends at 0x3F4ECC, calls
     * vtable 0x200 at 0x3F50B4), where a terminal checks its lock and the hacking skill, so it opens to its menu.
     */
    class Sinks : public RE::BSTEventSink<RE::TESEquipEvent>, public RE::BSTEventSink<RE::TESActivateEvent>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent& event, RE::BSTEventSource<RE::TESEquipEvent>*) override
        {
            if (g_infiniteItems && event.equipped && event.actor.get() == RE::PlayerCharacter::GetSingleton()) {
                const auto form = RE::TESForm::GetFormByID(event.baseObject);
                if (form && form->GetFormType() == RE::ENUM_FORM_ID::kALCH) {
                    std::scoped_lock lock(g_eventsLock);
                    g_usedItems.push_back(event.baseObject);
                }
            }
            return RE::BSEventNotifyControl::kContinue;
        }

        RE::BSEventNotifyControl ProcessEvent(const RE::TESActivateEvent& event, RE::BSTEventSource<RE::TESActivateEvent>*) override
        {
            if (g_instantTerminals && event.actionRef.get() == RE::PlayerCharacter::GetSingleton()) {
                const auto terminal = event.objectActivated.get();
                const auto base = terminal ? terminal->GetObjectReference() : nullptr;
                if (base && base->GetFormType() == RE::ENUM_FORM_ID::kTERM) {
                    unlockTerminal(*terminal);
                }
            }
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    Sinks g_sinks;

    /**
     * Registers the equip sink the first time Infinite items turns on, so the game's equips call nothing of the mod's
     * until the cheat is used. It stays registered for the run, through loads, and acts only while the cheat is on.
     */
    void registerEquipSink()
    {
        static bool registered = false;
        if (!std::exchange(registered, true)) {
            RE::TESEquipEvent::GetEventSource()->RegisterSink(&g_sinks);
            logger::info("Player: equip event sink registered");
        }
    }

    /**
     * Registers the activate sink the first time Instant terminals turns on, as the equip sink is for Infinite items.
     */
    void registerActivateSink()
    {
        static bool registered = false;
        if (!std::exchange(registered, true)) {
            // VR 0x42A390, the same lazy static event source getter as TESFurnitureEvent's 0x42B330
            RE::TESActivateEvent::GetEventSource()->RegisterSink(&g_sinks);
            logger::info("Player: activate event sink registered");
        }
    }

    /**
     * Takes away the hunger, thirst and tiredness the player has, as eating, drinking and sleeping would: through
     * Survival's manager (Hardcore:HC_ManagerScript's ModFoodPoolAndUpdateHungerEffects as eating a corpse calls it,
     * past the food clamp, and ModDrinkPoolAndUpdateThirstEffects), queued on the Papyrus VM, and the sleep need and the
     * action points they took at once. With the rules held off, the manager re-equips no stage after it.
     */
    void cureSurvivalNeeds(RE::PlayerCharacter& player)
    {
        if (const auto manager = RE::TESForm::GetFormByID<RE::TESQuest>(HC_MANAGER_QUEST)) {
            f4cf::game::callPapyrusMethod(manager, "ModFoodPoolAndUpdateHungerEffects", CURE_FOOD, true);
            for (int drink = 0; drink < CURE_DRINKS; ++drink) {
                f4cf::game::callPapyrusMethod(manager, "ModDrinkPoolAndUpdateThirstEffects", CURE_DRINK);
            }
        }
        if (const auto sleep = RE::TESForm::GetFormByID<RE::ActorValueInfo>(HC_SLEEP_EFFECT)) {
            player.SetBaseActorValue(*sleep, SLEEP_RESTED);
        }
        if (const auto fatigue = RE::TESForm::GetFormByID<RE::ActorValueInfo>(FATIGUE)) {
            player.RestoreActorValue(*fatigue, FATIGUE_RESTORE);
        }
        logger::info("Player: survival needs cured");
    }

    ActionResult switched(const std::string& id, const bool on)
    {
        auto result = ActionResult::done(common::formatText(on ? "player.cheat.on" : "player.cheat.off", common::text("action." + id)));
        result.data = { { "on", on } };
        return result;
    }

    /**
     * A cheat that is on or off by its flag, with what turning it on or off does besides.
     */
    Action flagCheat(const char* id, bool* flag, std::function<void(bool)> onChange = {})
    {
        auto turn = [=](const bool on) {
            *flag = on;
            if (onChange) {
                onChange(on);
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
                    return *flag;
                },
            .turnOff =
                [=] {
                    return turn(false);
                } };
    }

    /**
     * The steps of a hold on a cheat's globals: set, put back, and after a load put back only where still as set.
     */
    HoldSteps stepsOf(CheatGlobals& globals)
    {
        return { .apply =
                     [&globals] {
                         globals.set();
                         return true;
                     },
            .putBack =
                [&globals] {
                    globals.putBack();
                },
            .afterLoad =
                [&globals] {
                    globals.putBackAfterLoad();
                } };
    }

    /**
     * A cheat that is on while its hold on some globals is, with what turning it on does besides.
     */
    Action globalsCheat(const char* id, CheatGlobals& globals, std::function<void()> onTurnedOn = {})
    {
        auto turn = [=, &globals](const bool on) {
            if (on) {
                g_holds->hold(id, stepsOf(globals));
                if (onTurnedOn) {
                    onTurnedOn();
                }
            } else {
                g_holds->release(id);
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
                    return g_holds->isOn(id);
                },
            .turnOff =
                [=] {
                    return turn(false);
                } };
    }

    /**
     * Gives back the aid items the player used since the last frame, one for each use.
     */
    void giveBackUsedItems(RE::PlayerCharacter& player)
    {
        std::vector<std::uint32_t> used;
        {
            std::scoped_lock lock(g_eventsLock);
            used.swap(g_usedItems);
        }
        for (const auto formId : used) {
            if (const auto item = RE::TESForm::GetFormByID<RE::TESBoundObject>(formId)) {
                cheats_tools::areas::items::addToPlayer(player, *item, 1);
                ++g_itemsGiven;
            }
        }
    }

}

namespace cheats_tools::areas::player
{
    /**
     * Registers Infinite items, Always legendary drops, Instant terminals and No survival needs. Infinite items and
     * Instant terminals register their event sink as they first turn on. No survival needs is refused outside a Survival
     * save, where the game has no needs (turning it off always runs), and cures the needs the player has as it turns on. Always legendary drops and No survival needs hold their globals in `holds`, so no
     * save keeps them.
     */
    void registerGameplayCheats(ActionRegistry& registry, CheatHolds& holds)
    {
        g_holds = &holds;
        registry.add(flagCheat(INFINITE_ITEMS, &g_infiniteItems, [](const bool on) {
            if (on) {
                registerEquipSink();
            }
        }));
        registry.add(globalsCheat(ALWAYS_LEGENDARY, g_legendaryGlobals));
        registry.add(flagCheat(INSTANT_TERMINALS, &g_instantTerminals, [](const bool on) {
            if (on) {
                registerActivateSink();
            }
        }));

        auto noNeeds = globalsCheat(NO_SURVIVAL_NEEDS, g_survivalNeedsGlobals, [] {
            if (const auto player = loadedPlayer()) {
                cureSurvivalNeeds(*player);
            }
        });
        const auto run = noNeeds.run;
        noNeeds.run = [run](const Params& params) {
            if (params.getBool("on") && !developer::isSurvival()) {
                return ActionResult::refused(common::text("player.noSurvivalNeeds.notSurvival"));
            }
            return run(params);
        };
        noNeeds.check = [](const Params&) {
            return g_holds->isOn(NO_SURVIVAL_NEEDS) || !loadedPlayer() || developer::isSurvival() ? std::string() : common::text("player.noSurvivalNeeds.notSurvival");
        };
        registry.add(std::move(noNeeds));
    }

    /**
     * Each frame: the aid items used given back.
     */
    void onGameplayFrameUpdate()
    {
        const auto player = loadedPlayer();
        if (player && g_infiniteItems) {
            giveBackUsedItems(*player);
        }
    }

    /**
     * On a new game and each save load: the cheats off. The two that hold globals went off with their holds, which the
     * session tracker ended.
     */
    void onGameplaySessionLoaded()
    {
        g_infiniteItems = false;
        g_instantTerminals = false;
        std::scoped_lock lock(g_eventsLock);
        g_usedItems.clear();
    }

    /**
     * The cheats' states for devbench's `player`, by their ids without "player.".
     */
    void addGameplayCheats(json& cheats)
    {
        cheats["infiniteItems"] = g_infiniteItems;
        cheats["alwaysLegendary"] = g_holds->isOn(ALWAYS_LEGENDARY);
        cheats["instantTerminals"] = g_instantTerminals;
        cheats["noSurvivalNeeds"] = g_holds->isOn(NO_SURVIVAL_NEEDS);
    }

    /**
     * For devbench's `player`: how many aid items Infinite items gave back this session, each legendary global's and
     * survival rule's value now (and from before, while held), and the last terminal Instant terminals unlocked.
     */
    json readGameplay()
    {
        json terminal;
        if (g_lastTerminal) {
            terminal = { { "name", g_lastTerminal->name }, { "formId", std::format("{:08X}", g_lastTerminal->formId) } };
        }
        return { { "itemsGiven", g_itemsGiven },
            { "legendaryGlobals", g_legendaryGlobals.read() },
            { "survivalNeedsGlobals", g_survivalNeedsGlobals.read() },
            { "lastTerminal", terminal } };
    }
}
