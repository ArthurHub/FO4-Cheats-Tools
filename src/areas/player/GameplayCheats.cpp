#include "GameplayCheats.h"

#include <array>
#include <format>
#include <mutex>
#include <optional>
#include <vector>

#include "Config.h"
#include "areas/items/Inventory.h"
#include "core/common/Texts.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::player::ALWAYS_LEGENDARY;
    using cheats_tools::areas::player::INFINITE_ITEMS;
    using cheats_tools::areas::player::INSTANT_TERMINALS;

    /**
     * A vanilla global Always legendary drops holds, and the value it holds it at.
     */
    struct LegendaryGlobal
    {
        std::uint32_t formId;
        float value;
    };

    // Fallout4.esm's globals Cheat Terminal's always legendary perk fragment sets (PRKF_CheatTerminal_AlwaysLeg):
    // ChanceLegendary, LL_EpicChance_Standard, LL_EpicChance_VendorBase and LL_EpicChance_Armor_Boss to 100, and
    // LL_ChanceNone_PowerArmorMod to 0
    constexpr std::array<LegendaryGlobal, 5> LEGENDARY_GLOBALS{
        { { 0x0016556E, 100.0f }, { 0x0003F1E4, 100.0f }, { 0x00240102, 100.0f }, { 0x00247555, 100.0f }, { 0x00154ACF, 0.0f } }
    };

    /**
     * A global Always legendary drops holds now, and its value from before.
     */
    struct HeldGlobal
    {
        RE::TESGlobal* global;
        float held;
        float original;
    };

    /**
     * What the last terminal Instant terminals unlocked: its name and form ID, and whether it was activated again.
     */
    struct UnlockedTerminal
    {
        std::string name;
        std::uint32_t formId = 0;
        bool activatedAgain = false;
    };

    bool g_infiniteItems = false;
    bool g_alwaysLegendary = false;
    bool g_instantTerminals = false;
    std::vector<HeldGlobal> g_held;
    int g_itemsGiven = 0;
    std::optional<UnlockedTerminal> g_lastTerminal;

    // what the event sinks saw, for the next frame: the aid items the player used, and the terminal the player sat at
    std::mutex g_eventsLock;
    std::vector<std::uint32_t> g_usedItems;
    RE::NiPointer<RE::TESObjectREFR> g_satAt;

    RE::PlayerCharacter* loadedPlayer()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? player : nullptr;
    }

    /**
     * The game's events the cheats act on: an aid item the player uses, and the furniture the player sits at. Each is
     * kept for the next frame, as the game may still be in the middle of the use or the sit.
     */
    class Sinks : public RE::BSTEventSink<RE::TESEquipEvent>, public RE::BSTEventSink<RE::TESFurnitureEvent>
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

        RE::BSEventNotifyControl ProcessEvent(const RE::TESFurnitureEvent& event, RE::BSTEventSource<RE::TESFurnitureEvent>*) override
        {
            if (g_instantTerminals && event.IsEnter() && event.actor.get() == RE::PlayerCharacter::GetSingleton()) {
                const auto furniture = event.targetFurniture.get();
                const auto base = furniture ? furniture->GetObjectReference() : nullptr;
                if (base && base->GetFormType() == RE::ENUM_FORM_ID::kTERM) {
                    std::scoped_lock lock(g_eventsLock);
                    g_satAt = event.targetFurniture;
                }
            }
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    Sinks g_sinks;

    /**
     * Holds the legendary globals at the cheat's values, keeping each one's value from before the first time.
     */
    void holdGlobals()
    {
        if (g_held.empty()) {
            for (const auto& [formId, value] : LEGENDARY_GLOBALS) {
                if (const auto global = RE::TESForm::GetFormByID<RE::TESGlobal>(formId)) {
                    g_held.push_back({ .global = global, .held = value, .original = global->value });
                }
            }
        }
        for (const auto& held : g_held) {
            held.global->value = held.held;
        }
    }

    /**
     * Puts each held global back to its value from before.
     */
    void putBackGlobals()
    {
        for (const auto& held : g_held) {
            held.global->value = held.original;
        }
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

    /**
     * Unlocks the locked terminal the player sat at since the last frame, as a hacked one is, and with
     * bTerminalOpensAgain activates it again, so its menu opens in place of the hacking game.
     */
    void unlockTerminalSatAt(RE::PlayerCharacter& player)
    {
        RE::NiPointer<RE::TESObjectREFR> terminal;
        {
            std::scoped_lock lock(g_eventsLock);
            terminal.reset(g_satAt.get());
            g_satAt.reset();
        }
        const auto lock = terminal ? terminal->GetLock() : nullptr;
        if (!lock || lock->GetLockLevel(terminal.get()) == RE::LOCK_LEVEL::kUnlocked) {
            return;
        }
        lock->SetLocked(false);
        terminal->AddLockChange();
        const bool again = cheats_tools::g_config.terminalOpensAgain;
        if (again) {
            terminal->ActivateRef(&player, nullptr, 1, false, false, false);
        }
        g_lastTerminal = UnlockedTerminal{ .name = terminal->GetDisplayFullName() ? terminal->GetDisplayFullName() : "", .formId = terminal->GetFormID(), .activatedAgain = again };
        logger::info("Player: terminal {:08X} unlocked{}", terminal->GetFormID(), again ? ", activated again" : "");
    }
}

namespace cheats_tools::areas::player
{
    /**
     * Registers Infinite items, Always legendary drops and Instant terminals.
     */
    void registerGameplayCheats(ActionRegistry& registry)
    {
        registry.add(flagCheat(INFINITE_ITEMS, &g_infiniteItems));
        registry.add(flagCheat(ALWAYS_LEGENDARY, &g_alwaysLegendary, [](const bool on) {
            if (on) {
                holdGlobals();
            } else {
                putBackGlobals();
                g_held.clear();
            }
        }));
        registry.add(flagCheat(INSTANT_TERMINALS, &g_instantTerminals));
    }

    /**
     * Once the game's data is loaded: the sinks of the aid items used and the furniture sat at.
     */
    void onGameplayGameDataLoaded()
    {
        RE::TESEquipEvent::GetEventSource()->RegisterSink(&g_sinks);
        RE::TESFurnitureEvent::GetEventSource()->RegisterSink(&g_sinks);
    }

    /**
     * Each frame: the aid items used given back, and the terminal sat at unlocked.
     */
    void onGameplayFrameUpdate()
    {
        const auto player = loadedPlayer();
        if (!player) {
            return;
        }
        if (g_infiniteItems) {
            giveBackUsedItems(*player);
        }
        if (g_instantTerminals) {
            unlockTerminalSatAt(*player);
        }
    }

    /**
     * On a new game and each save load: the cheats off. A global still at the value the cheat held it at is put back,
     * as one the load gave no value of its own keeps the one in memory.
     */
    void onGameplaySessionLoaded()
    {
        for (const auto& held : g_held) {
            if (common::fEqual(held.global->value, held.held)) {
                held.global->value = held.original;
            }
        }
        g_held.clear();
        g_infiniteItems = false;
        g_alwaysLegendary = false;
        g_instantTerminals = false;
        std::scoped_lock lock(g_eventsLock);
        g_usedItems.clear();
        g_satAt.reset();
    }

    /**
     * F4SE's pre-save message, before the save is written: the globals put back, so the save keeps nothing of the cheat.
     */
    void onGameplayGameSaving()
    {
        putBackGlobals();
    }

    /**
     * After the save is written, on the next frame: the globals held again while the cheat is on.
     */
    void onGameplayGameSaved()
    {
        if (g_alwaysLegendary) {
            holdGlobals();
        }
    }

    /**
     * The cheats' states for devbench's `player`, by their ids without "player.".
     */
    void addGameplayCheats(json& cheats)
    {
        cheats["infiniteItems"] = g_infiniteItems;
        cheats["alwaysLegendary"] = g_alwaysLegendary;
        cheats["instantTerminals"] = g_instantTerminals;
    }

    /**
     * For devbench's `player`: how many aid items Infinite items gave back this session, each legendary global's value
     * now (and from before, while held), and the last terminal Instant terminals unlocked.
     */
    json readGameplay()
    {
        json globals = json::array();
        for (const auto& [formId, value] : LEGENDARY_GLOBALS) {
            const auto global = RE::TESForm::GetFormByID<RE::TESGlobal>(formId);
            json read{ { "formId", std::format("{:08X}", formId) }, { "name", global ? global->formEditorID.c_str() : "" }, { "value", global ? json(global->value) : json() } };
            for (const auto& held : g_held) {
                if (held.global == global) {
                    read["original"] = held.original;
                }
            }
            globals.push_back(read);
        }
        json terminal;
        if (g_lastTerminal) {
            terminal = { { "name", g_lastTerminal->name }, { "formId", std::format("{:08X}", g_lastTerminal->formId) }, { "activatedAgain", g_lastTerminal->activatedAgain } };
        }
        return { { "itemsGiven", g_itemsGiven }, { "legendaryGlobals", globals }, { "lastTerminal", terminal } };
    }
}
