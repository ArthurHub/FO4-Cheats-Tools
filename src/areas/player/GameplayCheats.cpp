#include "GameplayCheats.h"

#include <array>
#include <format>
#include <mutex>
#include <optional>
#include <vector>

#include "areas/items/Inventory.h"
#include "core/common/CommonUtils.h"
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
     * What the last terminal Instant terminals unlocked: its name and form ID.
     */
    struct UnlockedTerminal
    {
        std::string name;
        std::uint32_t formId = 0;
    };

    bool g_infiniteItems = false;
    bool g_alwaysLegendary = false;
    bool g_instantTerminals = false;
    std::vector<HeldGlobal> g_held;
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
     * Once the game's data is loaded: the sinks of the aid items used and the references activated.
     */
    void onGameplayGameDataLoaded()
    {
        RE::TESEquipEvent::GetEventSource()->RegisterSink(&g_sinks);
        // VR 0x42A390, the same lazy static event source getter as TESFurnitureEvent's 0x42B330
        RE::TESActivateEvent::GetEventSource()->RegisterSink(&g_sinks);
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
            terminal = { { "name", g_lastTerminal->name }, { "formId", std::format("{:08X}", g_lastTerminal->formId) } };
        }
        return { { "itemsGiven", g_itemsGiven }, { "legendaryGlobals", globals }, { "lastTerminal", terminal } };
    }
}
