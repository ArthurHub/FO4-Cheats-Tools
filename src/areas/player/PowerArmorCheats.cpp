#include "PowerArmorCheats.h"

#include "core/common/Texts.h"
#include "core/game/PlayerNodes.h"
#include "core/game/PowerArmor.h"

using json = nlohmann::json;
using f4cf::game::getLoadedPlayer;
using f4cf::game::getPlayer;
using f4cf::game::HoldSteps;
using f4cf::game::SaveHolds;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::player::INFINITE_FUSION_CORE;
    using cheats_tools::areas::player::POWER_ARMOR_NEVER_BREAKS;
    using cheats_tools::areas::player::REPAIR_POWER_ARMOR;

    // Fallout4.esm's default object PowerArmorPreventArmorDamageKeyword_DO, which names the keyword the engine checks
    // on an actor before it damages the power armor worn (PowerArmorPreventArmorDamageKeyword, 0x1EDF43)
    constexpr std::uint32_t PREVENT_ARMOR_DAMAGE_DEFAULT_OBJECT = 0x001EDF42;

    // the slots' names in devbench's `player`, in the slots' order
    constexpr std::array<const char*, f4cf::game::POWER_ARMOR_SLOTS> CONDITION_NAMES{ "head", "torso", "leftArm", "rightArm", "leftLeg", "rightLeg" };

    SaveHolds* g_holds = nullptr;
    bool g_infiniteFusionCore = false;

    /**
     * The keyword that keeps the worn power armor from damage, as the game's default object names it.
     */
    RE::BGSKeyword* preventDamageKeyword()
    {
        const auto defaultObject = RE::TESForm::GetFormByID<RE::BGSDefaultObject>(PREVENT_ARMOR_DAMAGE_DEFAULT_OBJECT);
        return defaultObject ? defaultObject->GetForm<RE::BGSKeyword>() : nullptr;
    }

    /**
     * The steps of never breaks' hold: the keyword put on the player and taken off. A keyword is on the player's reference,
     * which needs no 3D, so both run whether its 3D is loaded or not, and a save made while it is not keeps no keyword.
     */
    HoldSteps keywordSteps()
    {
        return { .apply =
                     [] {
                         const auto player = getPlayer();
                         const auto keyword = preventDamageKeyword();
                         if (!player || !keyword) {
                             return false;
                         }
                         player->AddKeyword(keyword);
                         return true;
                     },
            .putBack =
                [] {
                    const auto player = getPlayer();
                    const auto keyword = preventDamageKeyword();
                    if (player && keyword) {
                        player->RemoveKeyword(keyword);
                    }
                } };
    }

    /**
     * Why Repair power armor cannot run now: no game loaded, or the player not in power armor. Empty where it can.
     */
    std::string whyNotRepair()
    {
        const auto player = getLoadedPlayer();
        if (!player) {
            return common::text("player.noGame");
        }
        return RE::PowerArmor::ActorInPowerArmor(*player) ? std::string() : common::text("player.repairPowerArmor.notWorn");
    }

    /**
     * Repair power armor: each piece of the worn power armor brought back to its full condition, a broken piece the game
     * took off equipped again; a slot with no piece is left alone, so no piece is made. The save keeps it, as the game's
     * own repair at a power armor station.
     */
    Action repairPowerArmor()
    {
        return { .id = REPAIR_POWER_ARMOR,
            .actionClass = ActionClass::Persistent,
            .run =
                [](const Params&) {
                    if (const auto why = whyNotRepair(); !why.empty()) {
                        return ActionResult::refused(why);
                    }
                    const int repaired = f4cf::game::repairPowerArmor(*getLoadedPlayer());
                    logger::info("Player: {} repaired {} pieces", REPAIR_POWER_ARMOR, repaired);
                    if (repaired == 0) {
                        return ActionResult::done(common::text("player.repairPowerArmor.full"));
                    }
                    auto result = ActionResult::done(common::pluralText("player.repairPowerArmor.done", repaired, repaired));
                    result.data = { { "repaired", repaired } };
                    return result;
                },
            .check =
                [](const Params&) {
                    return whyNotRepair();
                } };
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
                    return getLoadedPlayer() || !on ? turn(on) : ActionResult::refused(common::text("player.noGame"));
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
     * Power armor never breaks: the keyword that keeps the worn power armor from damage held on the player while on,
     * so no save keeps it.
     */
    Action neverBreaks()
    {
        auto turn = [](const bool on) {
            if (!on) {
                g_holds->release(POWER_ARMOR_NEVER_BREAKS);
            } else if (getLoadedPlayer() && preventDamageKeyword()) {
                g_holds->hold(POWER_ARMOR_NEVER_BREAKS, keywordSteps());
            } else {
                return ActionResult::failed(common::formatText("items.mods.noForm", std::format("{:08X}", PREVENT_ARMOR_DAMAGE_DEFAULT_OBJECT)));
            }
            logger::info("Player: {} {}", POWER_ARMOR_NEVER_BREAKS, on ? "on" : "off");
            return switched(POWER_ARMOR_NEVER_BREAKS, on);
        };
        return { .id = POWER_ARMOR_NEVER_BREAKS,
            .actionClass = ActionClass::Temporary,
            .params = { { .name = "on", .type = ParamType::Bool } },
            .run =
                [=](const Params& params) {
                    const bool on = params.getBool("on");
                    return getLoadedPlayer() || !on ? turn(on) : ActionResult::refused(common::text("player.noGame"));
                },
            .isOn =
                [] {
                    return g_holds->isOn(POWER_ARMOR_NEVER_BREAKS);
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
     * Registers the power armor cheats: Infinite fusion core and Power armor never breaks, and Repair power armor.
     */
    void registerPowerArmorCheats(ActionRegistry& registry, SaveHolds& holds)
    {
        g_holds = &holds;
        registry.add(infiniteFusionCore());
        registry.add(neverBreaks());
        registry.add(repairPowerArmor());
    }

    /**
     * Each frame while Infinite fusion core is on: the charge of the power armor the player wears brought back to full.
     */
    void onPowerArmorFrameUpdate()
    {
        if (!g_infiniteFusionCore) {
            return;
        }
        if (const auto player = getLoadedPlayer()) {
            f4cf::game::refillPowerArmorCharge(*player);
        }
    }

    /**
     * On a new game and each save load: Infinite fusion core off. Never breaks went off with its hold, which the session
     * tracker ended: the keyword is taken off the player, whose reference stays in memory across a load.
     */
    void onPowerArmorSessionLoaded()
    {
        g_infiniteFusionCore = false;
    }

    /**
     * The power armor cheats' states for devbench's `player`, by their ids without "player.".
     */
    void addPowerArmorCheats(json& cheats)
    {
        cheats["infiniteFusionCore"] = g_infiniteFusionCore;
        cheats["powerArmorNeverBreaks"] = g_holds->isOn(POWER_ARMOR_NEVER_BREAKS);
    }

    /**
     * The power armor for devbench's `player`: whether the player wears it, the charge (the PowerArmorBattery actor
     * value, current and maximum), each piece's condition (its actor value while worn: current, permanent and base) and
     * whether a piece is worn in its slot, and whether the mod has the keyword that keeps it from damage on the player.
     */
    json readPowerArmor()
    {
        const auto player = getLoadedPlayer();
        if (!player) {
            return json();
        }
        const auto charge = f4cf::game::getPowerArmorCharge(*player);
        json condition = json::object();
        const auto worn = f4cf::game::getWornPowerArmor(*player);
        for (std::size_t slot = 0; slot < worn.size(); ++slot) {
            const auto& value = f4cf::game::getPowerArmorConditionValue(static_cast<f4cf::game::PowerArmorSlot>(slot));
            condition[CONDITION_NAMES[slot]] = { player->GetActorValue(value), player->GetPermanentActorValue(value), player->GetBaseActorValue(value), worn[slot].has_value() };
        }
        return { { "worn", RE::PowerArmor::ActorInPowerArmor(*player) },
            { "charge", charge.current },
            { "chargeMax", charge.capacity },
            { "condition", condition },
            { "keywordOn", g_holds->isApplied(POWER_ARMOR_NEVER_BREAKS) } };
    }
}
