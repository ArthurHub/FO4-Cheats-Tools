#include "PowerArmorCheats.h"

#include "core/common/Texts.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::player::INFINITE_FUSION_CORE;
    using cheats_tools::areas::player::POWER_ARMOR_NEVER_BREAKS;

    // Fallout4.esm's default object PowerArmorPreventArmorDamageKeyword_DO, which names the keyword the engine checks
    // on an actor before it damages the power armor worn (PowerArmorPreventArmorDamageKeyword, 0x1EDF43)
    constexpr std::uint32_t PREVENT_ARMOR_DAMAGE_DEFAULT_OBJECT = 0x001EDF42;

    bool g_infiniteFusionCore = false;
    bool g_neverBreaks = false;
    // the keyword is on the player: never breaks is on, and no save is being written
    bool g_keywordOn = false;

    RE::PlayerCharacter* loadedPlayer()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? player : nullptr;
    }

    /**
     * The keyword that keeps the worn power armor from damage, as the game's default object names it.
     */
    RE::BGSKeyword* preventDamageKeyword()
    {
        const auto defaultObject = RE::TESForm::GetFormByID<RE::BGSDefaultObject>(PREVENT_ARMOR_DAMAGE_DEFAULT_OBJECT);
        return defaultObject ? defaultObject->GetForm<RE::BGSKeyword>() : nullptr;
    }

    /**
     * Puts the keyword on the player or takes it off, where it is not so already.
     */
    void setKeyword(RE::PlayerCharacter& player, RE::BGSKeyword& keyword, const bool on)
    {
        if (on == g_keywordOn) {
            return;
        }
        if (on) {
            player.AddKeyword(&keyword);
        } else {
            player.RemoveKeyword(&keyword);
        }
        g_keywordOn = on;
    }

    ActionResult switched(const std::string& id, const bool on)
    {
        auto result = ActionResult::done(common::formatText(on ? "player.cheat.on" : "player.cheat.off", common::text("action." + id)));
        result.data = { { "on", on } };
        return result;
    }

    /**
     * Infinite fusion core: the worn power armor's charge refilled each frame while on.
     */
    Action infiniteFusionCore()
    {
        auto turn = [](const bool on) {
            g_infiniteFusionCore = on;
            logger::info("Player: {} {}", INFINITE_FUSION_CORE, on ? "on" : "off");
            return switched(INFINITE_FUSION_CORE, on);
        };
        return { .id = INFINITE_FUSION_CORE,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [=](const Params& params) {
                    const bool on = params.getBool("on");
                    return loadedPlayer() || !on ? turn(on) : ActionResult::refused(common::text("player.noGame"));
                },
            .isOn =
                [] {
                    return g_infiniteFusionCore;
                },
            .turnOff =
                [=] {
                    return turn(false);
                } };
    }

    /**
     * Power armor never breaks: the keyword that keeps the worn power armor from damage on the player while on.
     */
    Action neverBreaks()
    {
        auto turn = [](const bool on) {
            const auto player = loadedPlayer();
            const auto keyword = preventDamageKeyword();
            if (player && keyword) {
                setKeyword(*player, *keyword, on);
            } else if (on) {
                return ActionResult::failed(common::formatText("items.mods.noForm", std::format("{:08X}", PREVENT_ARMOR_DAMAGE_DEFAULT_OBJECT)));
            }
            g_neverBreaks = on;
            logger::info("Player: {} {}", POWER_ARMOR_NEVER_BREAKS, on ? "on" : "off");
            return switched(POWER_ARMOR_NEVER_BREAKS, on);
        };
        return { .id = POWER_ARMOR_NEVER_BREAKS,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [=](const Params& params) {
                    const bool on = params.getBool("on");
                    return loadedPlayer() || !on ? turn(on) : ActionResult::refused(common::text("player.noGame"));
                },
            .isOn =
                [] {
                    return g_neverBreaks;
                },
            .turnOff =
                [=] {
                    return turn(false);
                } };
    }
}

namespace cheats_tools::areas::player
{
    /**
     * Registers the power armor cheats: Infinite fusion core and Power armor never breaks.
     */
    void registerPowerArmorCheats(ActionRegistry& registry)
    {
        registry.add(infiniteFusionCore());
        registry.add(neverBreaks());
    }

    /**
     * Each frame while Infinite fusion core is on and the player wears power armor: its charge, the player's
     * PowerArmorBattery actor value while it is worn, brought back to its maximum. The game writes that value to the
     * core's health as the player steps out.
     */
    void onPowerArmorFrameUpdate()
    {
        if (!g_infiniteFusionCore) {
            return;
        }
        const auto player = loadedPlayer();
        if (!player || !RE::PowerArmor::ActorInPowerArmor(*player)) {
            return;
        }
        const auto& battery = *RE::ActorValue::GetSingleton()->powerArmorBattery;
        if (const float missing = player->GetPermanentActorValue(battery) - player->GetActorValue(battery); missing > 0.0f) {
            player->RestoreActorValue(battery, missing);
        }
    }

    /**
     * On a new game and each save load: the cheats off, the keyword taken off the player where the mod put it on, as the
     * player's reference stays in memory across a load.
     */
    void onPowerArmorSessionLoaded()
    {
        g_infiniteFusionCore = false;
        g_neverBreaks = false;
        const auto player = loadedPlayer();
        const auto keyword = preventDamageKeyword();
        if (player && keyword) {
            setKeyword(*player, *keyword, false);
        }
        g_keywordOn = false;
    }

    /**
     * F4SE's pre-save message, before the save is written: the keyword taken off the player, so the save keeps nothing of
     * the cheat.
     */
    void onPowerArmorGameSaving()
    {
        const auto player = loadedPlayer();
        const auto keyword = preventDamageKeyword();
        if (player && keyword) {
            setKeyword(*player, *keyword, false);
        }
    }

    /**
     * After the save is written, on the next frame: the keyword put back on the player while never breaks is on.
     */
    void onPowerArmorGameSaved()
    {
        const auto player = loadedPlayer();
        const auto keyword = preventDamageKeyword();
        if (player && keyword && g_neverBreaks) {
            setKeyword(*player, *keyword, true);
        }
    }

    /**
     * The power armor cheats' states for devbench's `player`, by their ids without "player.".
     */
    void addPowerArmorCheats(json& cheats)
    {
        cheats["infiniteFusionCore"] = g_infiniteFusionCore;
        cheats["powerArmorNeverBreaks"] = g_neverBreaks;
    }

    /**
     * The power armor for devbench's `player`: whether the player wears it, the charge (the PowerArmorBattery actor
     * value, current and maximum), each piece's condition (its actor value while worn, current and maximum), and whether
     * the mod has the keyword that keeps it from damage on the player.
     */
    json readPowerArmor()
    {
        const auto player = loadedPlayer();
        if (!player) {
            return json();
        }
        const auto values = RE::ActorValue::GetSingleton();
        const auto& battery = *values->powerArmorBattery;
        json condition = json::object();
        for (const auto& [name, info] : { std::pair{ "head", values->powerArmorHeadCondition },
                 std::pair{ "torso", values->powerArmorTorsoCondition },
                 std::pair{ "leftArm", values->powerArmorLeftArmCondition },
                 std::pair{ "rightArm", values->powerArmorRightArmCondition },
                 std::pair{ "leftLeg", values->powerArmorLeftLegCondition },
                 std::pair{ "rightLeg", values->powerArmorRightLegCondition } }) {
            condition[name] = { player->GetActorValue(*info), player->GetPermanentActorValue(*info) };
        }
        return { { "worn", RE::PowerArmor::ActorInPowerArmor(*player) },
            { "charge", player->GetActorValue(battery) },
            { "chargeMax", player->GetPermanentActorValue(battery) },
            { "condition", condition },
            { "keywordOn", g_keywordOn } };
    }
}
