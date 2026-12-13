#include "PowerArmorCheats.h"

#include "areas/items/Inventory.h"
#include "core/common/Texts.h"
#include "items/PowerArmorSets.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::player::INFINITE_FUSION_CORE;
    using cheats_tools::areas::player::POWER_ARMOR_NEVER_BREAKS;
    using cheats_tools::areas::player::REPAIR_POWER_ARMOR;

    // a worn piece's condition actor value at full condition: the piece's health as a percent
    constexpr float FULL_CONDITION = 100.0f;

    // Fallout4.esm's default object PowerArmorPreventArmorDamageKeyword_DO, which names the keyword the engine checks
    // on an actor before it damages the power armor worn (PowerArmorPreventArmorDamageKeyword, 0x1EDF43)
    constexpr std::uint32_t PREVENT_ARMOR_DAMAGE_DEFAULT_OBJECT = 0x001EDF42;

    CheatHolds* g_holds = nullptr;
    bool g_infiniteFusionCore = false;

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
     * The steps of never breaks' hold: the keyword put on the player, where the player is loaded, and taken off.
     */
    HoldSteps keywordSteps()
    {
        return { .apply =
                     [] {
                         const auto player = loadedPlayer();
                         const auto keyword = preventDamageKeyword();
                         if (!player || !keyword) {
                             return false;
                         }
                         player->AddKeyword(keyword);
                         return true;
                     },
            .putBack =
                [] {
                    const auto player = loadedPlayer();
                    const auto keyword = preventDamageKeyword();
                    if (player && keyword) {
                        player->RemoveKeyword(keyword);
                    }
                } };
    }

    /**
     * The six pieces' condition actor values, by their names in devbench's `player`, in the slots' order: a worn piece's
     * condition is the player's value while the armor is worn, a percent of its health, which a hit lowers in its
     * permanent value, not as damage.
     */
    std::array<std::pair<const char*, RE::ActorValueInfo*>, cheats_tools::items::POWER_ARMOR_SLOTS> pieceConditions()
    {
        const auto values = RE::ActorValue::GetSingleton();
        return { std::pair{ "head", values->powerArmorHeadCondition },
            std::pair{ "torso", values->powerArmorTorsoCondition },
            std::pair{ "leftArm", values->powerArmorLeftArmCondition },
            std::pair{ "rightArm", values->powerArmorRightArmCondition },
            std::pair{ "leftLeg", values->powerArmorLeftLegCondition },
            std::pair{ "rightLeg", values->powerArmorRightLegCondition } };
    }

    /**
     * The power armor slot an item fills, by its slot keyword (dn_PowerArmor_LeftArm); none for any other item.
     */
    std::optional<cheats_tools::items::PowerArmorSlot> slotOfItem(const RE::TESBoundObject& object)
    {
        const auto keywords = object.As<RE::BGSKeywordForm>();
        for (std::uint32_t i = 0; keywords && i < keywords->numKeywords; ++i) {
            if (const auto keyword = keywords->keywords[i]) {
                if (const auto slot = cheats_tools::items::powerArmorSlotOfKeyword(keyword->formEditorID.c_str())) {
                    return slot;
                }
            }
        }
        return std::nullopt;
    }

    /**
     * Each equipped stack of a power armor piece in the player's inventory, with its slot and item, under the inventory's lock:
     * while the player is in power armor, the frame's pieces are the player's, worn. A write lock where `write`, as
     * a stack's extra data is changed under it.
     */
    template <class OnPiece>
    void forEachWornPiece(RE::PlayerCharacter& player, const bool write, OnPiece&& onPiece)
    {
        if (!player.inventoryList) {
            return;
        }
        const auto walk = [&] {
            for (auto& item : player.inventoryList->data) {
                const auto slot = item.object ? slotOfItem(*item.object) : std::nullopt;
                for (auto stack = item.stackData.get(); slot && stack; stack = stack->nextStack.get()) {
                    if (stack->IsEquipped()) {
                        onPiece(*slot, *item.object, *stack);
                    }
                }
            }
        };
        if (write) {
            const RE::BSAutoWriteLock lock{ player.inventoryList->rwLock };
            walk();
        } else {
            const RE::BSAutoReadLock lock{ player.inventoryList->rwLock };
            walk();
        }
    }

    /**
     * The slots the player wears a power armor piece in.
     */
    std::array<bool, cheats_tools::items::POWER_ARMOR_SLOTS> wornSlots(RE::PlayerCharacter& player)
    {
        std::array<bool, cheats_tools::items::POWER_ARMOR_SLOTS> worn{};
        forEachWornPiece(player, false, [&](const cheats_tools::items::PowerArmorSlot slot, RE::TESBoundObject&, RE::BGSInventoryItem::Stack&) {
            worn[static_cast<std::size_t>(slot)] = true;
        });
        return worn;
    }

    /**
     * The worn pieces' own health set back to full, their stacks' ExtraHealth (a fraction, none where full): the game
     * lowers it as the piece is hit and keeps it when the player steps out, whatever the condition value says. The
     * pieces that had lost health, by slot, null for the others.
     */
    std::array<RE::TESBoundObject*, cheats_tools::items::POWER_ARMOR_SLOTS> repairWornItems(RE::PlayerCharacter& player)
    {
        std::array<RE::TESBoundObject*, cheats_tools::items::POWER_ARMOR_SLOTS> repaired{};
        forEachWornPiece(player, true, [&](const cheats_tools::items::PowerArmorSlot slot, RE::TESBoundObject& object, RE::BGSInventoryItem::Stack& stack) {
            const auto health = stack.extra ? stack.extra->GetByType<RE::ExtraHealth>() : nullptr;
            if (health && health->health < 1.0f) {
                health->health = 1.0f;
                repaired[static_cast<std::size_t>(slot)] = &object;
            }
        });
        return repaired;
    }

    /**
     * A broken piece the game took off: one in the player's inventory, not equipped, whose health is 0, for a slot no
     * piece is worn in. The game unequips a piece whose health reaches 0, and it stays in the inventory.
     */
    struct BrokenPiece
    {
        RE::TESBoundObject* object = nullptr;
        std::uint32_t stack = 0;
        std::size_t slot = 0;
    };

    /**
     * The broken pieces of the empty slots, one a slot, their health set full under the inventory's write lock, so they
     * can be equipped again.
     */
    std::vector<BrokenPiece> mendBrokenPieces(RE::PlayerCharacter& player, const std::array<bool, cheats_tools::items::POWER_ARMOR_SLOTS>& worn)
    {
        std::vector<BrokenPiece> mended;
        if (!player.inventoryList) {
            return mended;
        }
        auto filled = worn;
        const RE::BSAutoWriteLock lock{ player.inventoryList->rwLock };
        for (auto& item : player.inventoryList->data) {
            const auto slot = item.object ? slotOfItem(*item.object) : std::nullopt;
            std::uint32_t index = 0;
            for (auto stack = item.stackData.get(); slot && stack; stack = stack->nextStack.get(), ++index) {
                const auto place = static_cast<std::size_t>(*slot);
                const auto health = stack->extra ? stack->extra->GetByType<RE::ExtraHealth>() : nullptr;
                if (filled[place] || stack->IsEquipped() || !health || health->health > 0.0f) {
                    continue;
                }
                health->health = 1.0f;
                filled[place] = true;
                mended.push_back({ .object = item.object, .stack = index, .slot = place });
            }
        }
        return mended;
    }

    /**
     * The mended broken pieces equipped again, with the arguments the item views' equip again uses.
     */
    void equipMended(RE::PlayerCharacter& player, const std::vector<BrokenPiece>& mended)
    {
        const auto manager = RE::ActorEquipManager::GetSingleton();
        for (const auto& piece : mended) {
            const RE::BGSObjectInstance instance(piece.object, nullptr);
            if (!manager || !manager->EquipObject(&player, instance, piece.stack, 1, nullptr, true, false, true, false, false)) {
                logger::warn("Player: {} did not equip {:08X} again", REPAIR_POWER_ARMOR, piece.object->GetFormID());
            }
        }
    }

    /**
     * Why Repair power armor cannot run now: no game loaded, or the player not in power armor. Empty where it can.
     */
    std::string whyNotRepair()
    {
        const auto player = loadedPlayer();
        if (!player) {
            return common::text("player.noGame");
        }
        return RE::PowerArmor::ActorInPowerArmor(*player) ? std::string() : common::text("player.repairPowerArmor.notWorn");
    }

    /**
     * Repair power armor: each piece of the worn power armor brought back to its full condition: the piece's own
     * health set full, and its condition value's base moved so its permanent value is 100, then any damage restored. A
     * broken piece the game took off is mended and equipped again; a slot with no piece is left alone, so no piece is
     * made. The save keeps it, as the game's own repair at a power armor station.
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
                    const auto player = loadedPlayer();
                    auto worn = wornSlots(*player);
                    const auto repairedItems = repairWornItems(*player);
                    // the Pip-Boy shows a worn piece's health as it was until the piece is equipped again
                    std::array<bool, cheats_tools::items::POWER_ARMOR_SLOTS> itemsRepaired{};
                    for (std::size_t slot = 0; slot < repairedItems.size(); ++slot) {
                        if (repairedItems[slot]) {
                            cheats_tools::areas::items::equipAgain(*player, *repairedItems[slot]);
                            itemsRepaired[slot] = true;
                        }
                    }
                    const auto mended = mendBrokenPieces(*player, worn);
                    equipMended(*player, mended);
                    for (const auto& piece : mended) {
                        worn[piece.slot] = true;
                        itemsRepaired[piece.slot] = true;
                    }
                    const auto conditions = pieceConditions();
                    int repaired = 0;
                    for (std::size_t slot = 0; slot < conditions.size(); ++slot) {
                        const auto& info = *conditions[slot].second;
                        const float lost = FULL_CONDITION - player->GetPermanentActorValue(info);
                        const float damage = player->GetPermanentActorValue(info) - player->GetActorValue(info);
                        if (!worn[slot] || (lost <= 0.0f && damage <= 0.0f && !itemsRepaired[slot])) {
                            continue;
                        }
                        if (lost > 0.0f) {
                            player->SetBaseActorValue(info, player->GetBaseActorValue(info) + lost);
                        }
                        if (const float left = player->GetPermanentActorValue(info) - player->GetActorValue(info); left > 0.0f) {
                            player->RestoreActorValue(info, left);
                        }
                        ++repaired;
                    }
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
     * Power armor never breaks: the keyword that keeps the worn power armor from damage held on the player while on,
     * so no save keeps it.
     */
    Action neverBreaks()
    {
        auto turn = [](const bool on) {
            if (!on) {
                g_holds->release(POWER_ARMOR_NEVER_BREAKS);
            } else if (loadedPlayer() && preventDamageKeyword()) {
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
                    return loadedPlayer() || !on ? turn(on) : ActionResult::refused(common::text("player.noGame"));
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
    void registerPowerArmorCheats(ActionRegistry& registry, CheatHolds& holds)
    {
        g_holds = &holds;
        registry.add(infiniteFusionCore());
        registry.add(neverBreaks());
        registry.add(repairPowerArmor());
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
        const auto player = loadedPlayer();
        if (!player) {
            return json();
        }
        const auto& battery = *RE::ActorValue::GetSingleton()->powerArmorBattery;
        json condition = json::object();
        const auto worn = wornSlots(*player);
        const auto conditions = pieceConditions();
        for (std::size_t slot = 0; slot < conditions.size(); ++slot) {
            const auto& [name, info] = conditions[slot];
            condition[name] = { player->GetActorValue(*info), player->GetPermanentActorValue(*info), player->GetBaseActorValue(*info), worn[slot] };
        }
        return { { "worn", RE::PowerArmor::ActorInPowerArmor(*player) },
            { "charge", player->GetActorValue(battery) },
            { "chargeMax", player->GetPermanentActorValue(battery) },
            { "condition", condition },
            { "keywordOn", g_holds->isApplied(POWER_ARMOR_NEVER_BREAKS) } };
    }
}
