#include "ModActions.h"

#include <algorithm>
#include <format>
#include <map>
#include <memory>
#include <optional>

#include "Inventory.h"
#include "ItemActions.h"
#include "ItemScan.h"
#include "ModScan.h"
#include "areas/GameForms.h"
#include "core/common/Texts.h"
#include "items/GameText.h"

using namespace cheats_tools::actions;
using namespace cheats_tools::items;
using cheats_tools::areas::items::ModStack;

namespace
{
    // the keyword of power armor pieces
    constexpr std::string_view POWER_ARMOR_KEYWORD = "ArmorTypePower";

    std::optional<ModIndex> g_modIndex;

    bool contains(const std::vector<std::uint32_t>& list, const std::uint32_t value)
    {
        return std::ranges::find(list, value) != list.end();
    }

    /**
     * The power armor keyword, found once by its editor ID among the data handler's keywords; null where it is not.
     */
    const RE::BGSKeyword* powerArmorKeyword()
    {
        static const RE::BGSKeyword* keyword = [] {
            const auto dataHandler = RE::TESDataHandler::GetSingleton();
            if (!dataHandler) {
                return static_cast<const RE::BGSKeyword*>(nullptr);
            }
            for (const auto found : dataHandler->GetFormArray<RE::BGSKeyword>()) {
                if (found && _stricmp(found->formEditorID.c_str(), POWER_ARMOR_KEYWORD.data()) == 0) {
                    return static_cast<const RE::BGSKeyword*>(found);
                }
            }
            return static_cast<const RE::BGSKeyword*>(nullptr);
        }();
        return keyword;
    }

    /**
     * Every weapon and armor stack of the player's inventory, read under the inventory's lock as Remove every item reads
     * it: the held weapon first, then the worn pieces, then the others in the inventory's order. A stack's name is the
     * instance's as the game shows it (BGSInventoryItem::GetDisplayFullName, the VR address library's 277641), its mods
     * its instance's (BGSObjectInstanceExtra's index data, a disabled one not attached), its keywords its instance's
     * where it has its own, as the game's BGSKeywordForm::GetInstanceKeywordData takes them (its instance from
     * BGSInventoryItem::GetInstanceData, 491493), else its record's, its legendary effect the extra data's
     * (ExtraDataList::GetLegendaryMod, 178075), and its dead mods those the game does not find as a mod by form ID.
     */
    std::vector<ModStack> readStacks(RE::PlayerCharacter& player)
    {
        std::vector<ModStack> stacks;
        if (!player.inventoryList) {
            return stacks;
        }
        const auto powerArmor = powerArmorKeyword();
        const RE::BSAutoReadLock lock{ player.inventoryList->rwLock };
        for (auto& item : player.inventoryList->data) {
            if (!item.object) {
                continue;
            }
            const auto type = item.object->GetFormType();
            if (type != RE::ENUM_FORM_ID::kWEAP && type != RE::ENUM_FORM_ID::kARMO) {
                continue;
            }
            const auto plugin = cheats_tools::areas::pluginOf(*item.object);
            const auto keywords = item.object->As<RE::BGSKeywordForm>();
            const ModStack base{ .formId = item.object->formID,
                .plugin = plugin ? plugin->first : std::string(),
                .localId = plugin ? plugin->second : 0,
                .baseName = gameTextToUtf8(RE::TESFullName::GetFullName(*item.object, false)),
                .bipedSlots = type == RE::ENUM_FORM_ID::kARMO ? cheats_tools::areas::items::bipedSlots(*item.object) : std::vector<int>(),
                .powerArmor = powerArmor && keywords && keywords->HasKeyword(powerArmor),
                .target = { .kind = type == RE::ENUM_FORM_ID::kWEAP ? ItemType::Weapon : ItemType::Armor,
                    .slots = cheats_tools::areas::items::recordSlots(*item.object),
                    .keywords = cheats_tools::areas::items::recordKeywords(*item.object) } };
            std::uint32_t index = 0;
            for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
                auto read = base;
                read.stack = index;
                read.count = stack->GetCount();
                read.equipped = stack->IsEquipped();
                if (const auto instanceData = item.GetInstanceData(index)) {
                    if (const auto own = instanceData->GetKeywordData()) {
                        read.target.keywords = cheats_tools::areas::items::keywordsOf(*own);
                    }
                }
                const auto shown = item.GetDisplayFullName(index);
                read.name = gameTextToUtf8(shown && shown[0] != '\0' ? std::string_view(shown) : RE::TESFullName::GetFullName(*item.object, false));
                if (const auto extra = stack->extra.get()) {
                    if (const auto instance = extra->GetByType<RE::BGSObjectInstanceExtra>(); instance && instance->values) {
                        for (const auto& data : instance->GetIndexData()) {
                            read.instance.push_back({ .formId = data.objectID, .index = data.index, .rank = data.rank, .disabled = data.disabled != 0 });
                            if (!RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(data.objectID)) {
                                ++read.deadMods;
                            }
                            if (data.disabled == 0 && data.objectID != 0) {
                                read.target.attached.push_back(data.objectID);
                            }
                        }
                    }
                    if (const auto legendary = extra->GetLegendaryMod()) {
                        read.legendary = legendary->formID;
                    }
                }
                stacks.push_back(std::move(read));
            }
        }
        std::ranges::stable_sort(stacks, {}, [](const ModStack& stack) {
            return stack.held() ? 0 : stack.worn() ? 1 : 2;
        });
        return stacks;
    }

    /**
     * The stack of an item a run names: its place in the item's chain, or with -1 the equipped one of the item, else its
     * first. None where the player carries no such stack.
     */
    const ModStack* givenStack(const std::vector<ModStack>& stacks, const std::uint32_t formId, const int stack)
    {
        const ModStack* first = nullptr;
        for (const auto& read : stacks) {
            if (read.formId != formId) {
                continue;
            }
            if (stack >= 0 ? read.stack == static_cast<std::uint32_t>(stack) : read.equipped) {
                return &read;
            }
            if (!first || read.stack < first->stack) {
                first = &read;
            }
        }
        return stack >= 0 ? nullptr : first;
    }

    /**
     * The item's form ID a run's `item` names, 0 for none given; none where its plugin or record is not in the game.
     */
    std::optional<std::uint32_t> itemFormOf(const Params& params)
    {
        const auto& ref = params.getForm("item");
        if (ref.plugin.empty()) {
            return 0u;
        }
        const auto form = cheats_tools::areas::formOf(ref);
        return form ? std::optional(form->formID) : std::nullopt;
    }

    /**
     * Why the player and the mods cannot be read now, empty where they can.
     */
    std::string notReady(const RE::PlayerCharacter* player, const ModIndex* index)
    {
        return !player || !player->loadedData || !index ? common::text("items.mods.notRead") : std::string();
    }

    /**
     * A mod's name for a result: the index's, else the game's, else its form ID.
     */
    std::string modName(const ModIndex& index, const std::uint32_t formId)
    {
        if (const auto place = index.findFormId(formId); place && !index.entries()[*place].name.empty()) {
            return index.entries()[*place].name;
        }
        const auto form = RE::TESForm::GetFormByID(formId);
        const auto name = form ? RE::TESFullName::GetFullName(*form, false) : std::string_view();
        return name.empty() ? std::format("{:08X}", formId) : gameTextToUtf8(name);
    }

    /**
     * What a pending run looks for in the player's stacks of its item: the item, whether the stack it acted on was
     * equipped, its name then, and the mod.
     */
    struct Acted
    {
        std::uint32_t formId = 0;
        bool equipped = false;
        std::string name;
        std::uint32_t mod = 0;
        std::string modName;
        bool drawn = false;
    };

    // how long a pending run waits for the weapon to be drawn before it asks again: the engine ignores a draw asked just
    // after the weapon's last switch settled
    constexpr std::chrono::milliseconds DRAW_RETRY{ 250 };

    /**
     * When a pending run last asked the game to draw the held weapon, and how many times.
     */
    struct DrawAsk
    {
        std::optional<std::chrono::steady_clock::time_point> at;
        int asks = 0;
    };

    /**
     * Whether the held weapon is drawn again after a write equipped it again, where it was drawn before: the game's
     * re-equip, its own after a mod write too (PostModifyInventoryItemMod), at times leaves it holstered on VR, the hand
     * empty until the trigger draws it. Until it is, the game is asked to draw it (PlayerCharacter::DrawWeaponMagicHands,
     * VR's vtable +0x648, as its own equip draw calls it), again every DRAW_RETRY. True for a run that had no weapon
     * drawn.
     */
    bool drawnAgain(const Acted& acted, DrawAsk& ask)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!acted.drawn || !player || player->GetWeaponMagicDrawn()) {
            return true;
        }
        const auto now = std::chrono::steady_clock::now();
        if (!ask.at || now - *ask.at >= DRAW_RETRY) {
            ask.at = now;
            ++ask.asks;
            player->DrawWeaponMagicHands(true);
            logger::info("Mods: {} is not drawn again after the re-equip, so it is drawn (ask {})", acted.name, ask.asks);
        }
        return false;
    }

    /**
     * The player's stacks now, none while no player is loaded, for a pending run's poll.
     */
    std::vector<ModStack> stacksNow()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? readStacks(*player) : std::vector<ModStack>();
    }

    /**
     * How many stacks of an item have a mod attached.
     */
    std::size_t stacksWithMod(const std::vector<ModStack>& stacks, const std::uint32_t formId, const std::uint32_t mod)
    {
        return static_cast<std::size_t>(std::ranges::count_if(stacks, [&](const ModStack& stack) {
            return stack.formId == formId && contains(stack.target.attached, mod);
        }));
    }

    /**
     * The place of the equipped stack of an item in the player's inventory, none where no stack of it is equipped.
     */
    std::optional<std::uint32_t> equippedStack(RE::PlayerCharacter& player, const RE::TESBoundObject& object)
    {
        if (!player.inventoryList) {
            return std::nullopt;
        }
        const RE::BSAutoReadLock lock{ player.inventoryList->rwLock };
        for (auto& item : player.inventoryList->data) {
            if (item.object != &object) {
                continue;
            }
            std::uint32_t index = 0;
            for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
                if (stack->IsEquipped()) {
                    return index;
                }
            }
        }
        return std::nullopt;
    }

    /**
     * Whether a mod of an instance's list is one the game finds as a mod, as its own BGSObjectInstanceExtra functions
     * take it; a dead one (a form ID of 0, as a plugin no longer loaded leaves one) applies nothing.
     */
    bool isLiveMod(const RE::BGSMod::ObjectIndexData& data)
    {
        return RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(data.objectID) != nullptr;
    }

    /**
     * Moves the dead mods of a stack's instance to the end of its list, the live ones keeping their order, in place under
     * the inventory's lock: the same entries in the same buffer, each dead one still there. The engine's
     * BGSObjectInstanceExtra::RemoveMod (1136607), which AddMod and RemoveInvalidMods call too, counts only the live mods
     * before the one it removes and removes by that place in the whole list, so a dead one before it would make it take
     * off the wrong one. Answers how many it moved past a live one.
     */
    std::size_t moveDeadModsLast(RE::PlayerCharacter& player, const RE::TESBoundObject& object, const std::uint32_t stackIndex)
    {
        if (!player.inventoryList) {
            return 0;
        }
        const RE::BSAutoWriteLock lock{ player.inventoryList->rwLock };
        for (auto& item : player.inventoryList->data) {
            if (item.object != &object) {
                continue;
            }
            std::uint32_t index = 0;
            for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
                if (index != stackIndex) {
                    continue;
                }
                const auto extra = stack->extra.get();
                const auto instance = extra ? extra->GetByType<RE::BGSObjectInstanceExtra>() : nullptr;
                if (!instance || !instance->values) {
                    return 0;
                }
                const auto mods = instance->GetIndexData();
                const auto firstDead = std::ranges::find_if_not(mods, isLiveMod);
                const auto live = std::ranges::count_if(firstDead, mods.end(), isLiveMod);
                std::ranges::stable_partition(mods, isLiveMod);
                return static_cast<std::size_t>(live);
            }
        }
        return 0;
    }

    /**
     * Attaches or removes a mod on one stack of an item the player carries, as the game's own
     * GameScript::ModifyInventoryItemMod does (the Papyrus natives' backend, the VR address library's 608383, read in
     * the VR binary) without its refusal of an item the player carries more than one of: the game's
     * BGSInventoryItem::ModifyModDataFunctor (its vtable 1045422; slot 0 to attach, 0xFF to remove) written to the stack
     * at its place (CheckStackIDFunctor) through BGSInventoryList::FindAndWriteStackDataForItem (1354005), split off a
     * stack of more than one, taking the equipped state with it (the write refuses that on a stack it does not split, so
     * a single one keeps it as the game's own does); then an equipped stack unequipped and equipped again, as
     * PostModifyInventoryItemMod (1153963) does, so the game builds it anew. An equip-locked stack is left as written.
     * A stack with dead mods has them moved to the end of its list first (moveDeadModsLast). Answers whether the game
     * wrote it, as far as the write tells: a removal from a stack with dead mods counts as written.
     */
    bool writeStackMod(RE::PlayerCharacter& player, RE::TESBoundObject& object, const ModStack& stack, RE::BGSMod::Attachment::Mod& mod, const bool attach)
    {
        if (stack.deadMods > 0) {
            if (const auto moved = moveDeadModsLast(player, object, stack.stack); moved > 0) {
                logger::info("Mods: moved {} dead mods of {} ({:08X}, stack {}) to the end of its list, past {} live ones",
                    stack.deadMods,
                    stack.name,
                    object.formID,
                    stack.stack,
                    moved);
            }
        }
        bool success = true;
        RE::BGSInventoryItem::CheckStackIDFunctor compare(stack.stack);
        RE::BGSInventoryItem::ModifyModDataFunctor write(&mod, attach ? 0 : static_cast<std::int8_t>(-1), attach, &success);
        write.transferEquippedToSplitStack = stack.equipped && stack.count > 1;
        player.FindAndWriteStackDataForInventoryItem(&object, compare, write);
        // a removal's success is the count of live mods before above the count of every mod after, which dead mods,
        // counted after only, make false: its run reads the stack back instead
        const bool written = success || (!attach && stack.deadMods > 0);
        if (!written || !stack.equipped) {
            return written;
        }
        if (write.equipLocked) {
            logger::warn("Mods: {:08X} is equip-locked, so it is not equipped again", object.formID);
            return true;
        }
        const auto manager = RE::ActorEquipManager::GetSingleton();
        const auto again = equippedStack(player, object);
        if (!manager || !again) {
            return true;
        }
        const RE::BGSObjectInstance unequip(&object, nullptr);
        manager->UnequipObject(&player, &unequip, 1, nullptr, 0xFFFFFFFF, false, false, true, false, nullptr);
        const RE::BGSObjectInstance equip(&object, nullptr);
        manager->EquipObject(&player, equip, *again, 1, nullptr, true, false, true, false, false);
        return true;
    }

    /**
     * The stack a result tells of, its name, place and whether it is equipped.
     */
    void addStackData(ActionResult& result, const ModStack& stack)
    {
        result.data.emplace_back("item", stack.name);
        result.data.emplace_back("stack", static_cast<int>(stack.stack));
        result.data.emplace_back("equipped", stack.equipped);
    }

    /**
     * Attaches a mod of the index to a stack of an item the player carries, as the workbench does (writeStackMod). With
     * no item, the held weapon, else the first worn piece the mod fits. Refused for a mod that does not fit, or that the
     * item has already. Pending until a stack of the item has the mod and is equipped again where the one picked was, a
     * held weapon drawn again where it was (drawnAgain), the result naming the item anew where the game renamed it; one
     * the game did not equip again fails, saying so, and one it did not draw again is done, saying to press the trigger.
     */
    ActionResult attachMod(const Params& params)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto index = cheats_tools::areas::items::modIndex();
        if (const auto why = notReady(player, index); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto& modRef = params.getForm("mod");
        const auto place = index->findForm(modRef.plugin, modRef.localId);
        if (!place) {
            return ActionResult::refused(common::formatText("items.attachMod.notFound", std::format("0x{:X}", modRef.localId), modRef.plugin));
        }
        const auto& entry = index->entries()[*place];
        const auto mod = RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(entry.formId);
        if (!mod) {
            return ActionResult::failed(common::formatText("items.mods.noForm", std::format("{:08X}", entry.formId)));
        }
        const auto name = modName(*index, entry.formId);
        const auto stacks = readStacks(*player);
        const auto itemForm = itemFormOf(params);
        const ModStack* target = nullptr;
        if (!itemForm) {
            const auto& ref = params.getForm("item");
            return ActionResult::refused(common::formatText("items.mods.notCarried", std::format("0x{:X}", ref.localId), ref.plugin));
        }
        if (*itemForm == 0) {
            const auto fitting = std::ranges::find_if(stacks, [&](const ModStack& stack) {
                return stack.equipped && index->fits(*place, stack.target);
            });
            if (fitting == stacks.end()) {
                return ActionResult::refused(common::formatText("items.attachMod.nothingFits", name));
            }
            target = &*fitting;
        } else {
            target = givenStack(stacks, *itemForm, params.getInt("stack"));
            if (!target) {
                const auto& ref = params.getForm("item");
                return ActionResult::refused(common::formatText("items.mods.notCarried", std::format("0x{:X}", ref.localId), ref.plugin));
            }
            if (!index->fits(*place, target->target)) {
                return ActionResult::refused(common::formatText("items.attachMod.doesNotFit", target->name, name));
            }
        }
        if (contains(target->target.attached, entry.formId)) {
            return ActionResult::refused(common::formatText("items.attachMod.already", name, target->name));
        }
        const auto item = RE::TESForm::GetFormByID<RE::TESBoundObject>(target->formId);
        if (!item) {
            return ActionResult::failed(common::formatText("items.mods.noForm", std::format("{:08X}", target->formId)));
        }
        const bool drawn = target->held() && player->GetWeaponMagicDrawn();
        if (!writeStackMod(*player, *item, *target, *mod, true)) {
            return ActionResult::failed(common::formatText("items.attachMod.notWritten", name, target->name));
        }
        logger::info("Mods: attaching {} ({:08X}) to {} ({:08X}, stack {}{})",
            entry.name,
            entry.formId,
            target->name,
            target->formId,
            target->stack,
            target->equipped ? ", equipped" : "");

        const Acted acted{ .formId = target->formId, .equipped = target->equipped, .name = target->name, .mod = entry.formId, .modName = name, .drawn = drawn };
        const auto before = stacksWithMod(stacks, target->formId, entry.formId);
        const auto ask = std::make_shared<DrawAsk>();
        return ActionResult::pendingUntil(
            common::formatText("items.attachMod.attaching", name, target->name),
            [acted, before, ask]() -> std::optional<ActionResult> {
                const auto now = stacksNow();
                const auto modded = std::ranges::find_if(now, [&](const ModStack& stack) {
                    return stack.formId == acted.formId && contains(stack.target.attached, acted.mod) && stack.equipped == acted.equipped;
                });
                if (stacksWithMod(now, acted.formId, acted.mod) <= before || modded == now.end() || !drawnAgain(acted, *ask)) {
                    return std::nullopt;
                }
                auto result = modded->name != acted.name ? ActionResult::done(common::formatText("items.attachMod.renamed", acted.modName, modded->name))
                                                         : ActionResult::done(common::formatText("items.attachMod.done", acted.modName, modded->name));
                addStackData(result, *modded);
                logger::info("Mods: {}", result.message);
                return result;
            },
            cheats_tools::areas::items::MOD_TIMEOUT,
            [acted, before] {
                const auto now = stacksNow();
                const auto modded = std::ranges::find_if(now, [&](const ModStack& stack) {
                    return stack.formId == acted.formId && contains(stack.target.attached, acted.mod) && stack.equipped == acted.equipped;
                });
                if (modded != now.end()) {
                    return ActionResult::done(common::formatText("items.mods.notDrawn", acted.modName, modded->name));
                }
                return ActionResult::failed(stacksWithMod(now, acted.formId, acted.mod) > before ? common::formatText("items.mods.notEquippedAgain", acted.modName, acted.name)
                                                                                                 : common::formatText("items.attachMod.timedOut", acted.modName, acted.name));
            });
    }

    /**
     * Why Attach with no item cannot run now, as a favorite or Rerun runs it: nothing held or worn takes the mod, or no
     * game is loaded. Empty with an item given, which the run checks, and for a mod the index does not have, which the
     * run names.
     */
    std::string checkAttach(const Params& params)
    {
        if (!params.getForm("item").plugin.empty()) {
            return {};
        }
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto index = cheats_tools::areas::items::modIndex();
        if (auto why = notReady(player, index); !why.empty()) {
            return why;
        }
        const auto& ref = params.getForm("mod");
        const auto place = index->findForm(ref.plugin, ref.localId);
        if (!place) {
            return {};
        }
        const auto stacks = readStacks(*player);
        const bool fits = std::ranges::any_of(stacks, [&](const ModStack& stack) {
            return stack.equipped && index->fits(*place, stack.target);
        });
        return fits ? std::string() : common::formatText("items.attachMod.nothingFits", modName(*index, index->entries()[*place].formId));
    }

    /**
     * Takes the legendary effect off a stack of an item the player carries, as the workbench does (writeStackMod). With
     * no item, the held weapon, else the first worn piece with one. Refused for an item with none. Pending until the
     * stack has none and is equipped again where it was, a held weapon drawn again where it was, its new name in the
     * result.
     */
    ActionResult removeLegendary(const Params& params)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto index = cheats_tools::areas::items::modIndex();
        if (const auto why = notReady(player, index); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto stacks = readStacks(*player);
        const auto itemForm = itemFormOf(params);
        const auto& ref = params.getForm("item");
        if (!itemForm) {
            return ActionResult::refused(common::formatText("items.mods.notCarried", std::format("0x{:X}", ref.localId), ref.plugin));
        }
        const ModStack* target = nullptr;
        if (*itemForm == 0) {
            const auto legendary = std::ranges::find_if(stacks, [](const ModStack& stack) {
                return stack.equipped && stack.legendary != 0;
            });
            if (legendary == stacks.end()) {
                return ActionResult::refused(common::text("items.removeLegendary.nothing"));
            }
            target = &*legendary;
        } else {
            target = givenStack(stacks, *itemForm, params.getInt("stack"));
            if (!target) {
                return ActionResult::refused(common::formatText("items.mods.notCarried", std::format("0x{:X}", ref.localId), ref.plugin));
            }
            if (target->legendary == 0) {
                return ActionResult::refused(common::formatText("items.removeLegendary.none", target->name));
            }
        }
        const auto item = RE::TESForm::GetFormByID<RE::TESBoundObject>(target->formId);
        const auto mod = RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(target->legendary);
        if (!item || !mod) {
            return ActionResult::failed(common::formatText("items.mods.noForm", std::format("{:08X}", item ? target->legendary : target->formId)));
        }
        const auto name = modName(*index, target->legendary);
        const bool drawn = target->held() && player->GetWeaponMagicDrawn();
        if (!writeStackMod(*player, *item, *target, *mod, false)) {
            return ActionResult::failed(common::formatText("items.removeLegendary.notWritten", name, target->name));
        }
        logger::info("Mods: removing {} ({:08X}) from {} ({:08X}, stack {})", name, target->legendary, target->name, target->formId, target->stack);

        const Acted acted{ .formId = target->formId, .equipped = target->equipped, .name = target->name, .mod = target->legendary, .modName = name, .drawn = drawn };
        const auto before = std::ranges::count_if(stacks, [&](const ModStack& stack) {
            return stack.formId == acted.formId && stack.legendary == acted.mod;
        });
        const auto ask = std::make_shared<DrawAsk>();
        return ActionResult::pendingUntil(
            common::formatText("items.removeLegendary.removing", name, target->name),
            [acted, before, ask]() -> std::optional<ActionResult> {
                const auto now = stacksNow();
                const auto left = std::ranges::count_if(now, [&](const ModStack& stack) {
                    return stack.formId == acted.formId && stack.legendary == acted.mod;
                });
                const auto cleared = std::ranges::find_if(now, [&](const ModStack& stack) {
                    return stack.formId == acted.formId && stack.legendary == 0 && stack.equipped == acted.equipped;
                });
                if (left >= before || cleared == now.end() || !drawnAgain(acted, *ask)) {
                    return std::nullopt;
                }
                auto result = ActionResult::done(common::formatText("items.removeLegendary.done", acted.modName, cleared->name));
                addStackData(result, *cleared);
                logger::info("Mods: {}", result.message);
                return result;
            },
            cheats_tools::areas::items::MOD_TIMEOUT,
            [acted, before] {
                const auto now = stacksNow();
                const auto left = std::ranges::count_if(now, [&](const ModStack& stack) {
                    return stack.formId == acted.formId && stack.legendary == acted.mod;
                });
                const auto cleared = std::ranges::find_if(now, [&](const ModStack& stack) {
                    return stack.formId == acted.formId && stack.legendary == 0 && stack.equipped == acted.equipped;
                });
                if (left < before && cleared != now.end()) {
                    return ActionResult::done(common::formatText("items.mods.notDrawn", acted.modName, cleared->name));
                }
                return ActionResult::failed(left < before ? common::formatText("items.mods.notEquippedAgain", acted.modName, acted.name)
                                                          : common::formatText("items.removeLegendary.timedOut", acted.modName, acted.name));
            });
    }

    /**
     * Equips a weapon or an armor the player carries, in place of what is held or worn in its slots, through
     * ActorEquipManager::EquipObject with RobCo PALM's arguments on VR (the VR address library's 988029, the stack's
     * instance from BGSInventoryItem::GetInstanceData, 491493). With -1, the first stack of the item not equipped.
     * Refused with no item, for a stack equipped already and for a power armor piece, which goes on a frame. Pending
     * until a stack of the item named as the one picked is equipped.
     */
    ActionResult equip(const Params& params)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto index = cheats_tools::areas::items::modIndex();
        if (const auto why = notReady(player, index); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto& ref = params.getForm("item");
        const auto itemForm = itemFormOf(params);
        if (itemForm && *itemForm == 0) {
            return ActionResult::refused(common::text("items.equip.noItem"));
        }
        const auto stacks = readStacks(*player);
        const ModStack* target = nullptr;
        if (itemForm && params.getInt("stack") < 0) {
            const auto free = std::ranges::find_if(stacks, [&](const ModStack& stack) {
                return stack.formId == *itemForm && !stack.equipped;
            });
            target = free != stacks.end() ? &*free : givenStack(stacks, *itemForm, -1);
        } else if (itemForm) {
            target = givenStack(stacks, *itemForm, params.getInt("stack"));
        }
        if (!target) {
            return ActionResult::refused(common::formatText("items.mods.notCarried", std::format("0x{:X}", ref.localId), ref.plugin));
        }
        if (target->powerArmor) {
            return ActionResult::refused(common::formatText("items.equip.powerArmor", target->name));
        }
        if (target->equipped) {
            return ActionResult::refused(common::formatText(target->held() ? "items.equip.held" : "items.equip.worn", target->name));
        }

        std::optional<RE::BGSObjectInstance> instance;
        if (player->inventoryList) {
            const RE::BSAutoReadLock lock{ player->inventoryList->rwLock };
            for (auto& item : player->inventoryList->data) {
                if (item.object && item.object->formID == target->formId) {
                    instance.emplace(item.object, item.GetInstanceData(target->stack));
                    break;
                }
            }
        }
        const auto manager = RE::ActorEquipManager::GetSingleton();
        if (!instance || !manager) {
            return ActionResult::failed(common::text("items.mods.callFailed"));
        }
        if (!manager->EquipObject(player, *instance, target->stack, 1, nullptr, false, false, true, true, false)) {
            return ActionResult::failed(common::formatText("items.equip.refusedByGame", target->name));
        }
        logger::info("Mods: equipping {} ({:08X}, stack {})", target->name, target->formId, target->stack);

        const Acted acted{ .formId = target->formId, .name = target->name };
        return ActionResult::pendingUntil(
            common::formatText("items.equip.equipping", target->name),
            [acted]() -> std::optional<ActionResult> {
                const auto now = stacksNow();
                const auto equipped = std::ranges::find_if(now, [&](const ModStack& stack) {
                    return stack.formId == acted.formId && stack.equipped && stack.name == acted.name;
                });
                if (equipped == now.end()) {
                    return std::nullopt;
                }
                auto result = ActionResult::done(common::formatText("items.equip.done", equipped->name));
                addStackData(result, *equipped);
                return result;
            },
            cheats_tools::areas::items::MOD_TIMEOUT,
            [acted] {
                return ActionResult::failed(common::formatText("items.equip.timedOut", acted.name));
            });
    }

    /**
     * The mod Attach attaches, as the index names it, else as the game does; empty where it is not in the game.
     */
    std::string describeMod(const Params& params)
    {
        const auto& ref = params.getForm("mod");
        const auto index = cheats_tools::areas::items::modIndex();
        if (const auto place = index ? index->findForm(ref.plugin, ref.localId) : std::nullopt) {
            return index->entries()[*place].name;
        }
        const auto form = cheats_tools::areas::formOf(ref);
        return form ? gameTextToUtf8(RE::TESFullName::GetFullName(*form, false)) : std::string();
    }

    // an item's builds: each set of mods its stacks have (sorted), with how many of the item have it
    using Builds = std::map<std::vector<std::uint32_t>, std::uint32_t>;

    /**
     * How many of an item have each set of mods, over all its stacks.
     */
    Builds buildsOf(const std::vector<ModStack>& stacks, const std::uint32_t formId)
    {
        Builds builds;
        for (const auto& stack : stacks) {
            if (stack.formId == formId) {
                auto mods = stack.target.attached;
                std::ranges::sort(mods);
                builds[std::move(mods)] += stack.count;
            }
        }
        return builds;
    }

    /**
     * The build that one more of the item has after a change, the first that grew, holding the mod given where it is not
     * 0; none where none grew.
     */
    std::optional<std::vector<std::uint32_t>> grownBuild(const Builds& before, const Builds& after, const std::uint32_t mod)
    {
        for (const auto& [mods, count] : after) {
            const auto old = before.find(mods);
            if ((old == before.end() || old->second < count) && (mod == 0 || std::ranges::binary_search(mods, mod))) {
                return mods;
            }
        }
        return std::nullopt;
    }

    /**
     * A stack of the item with a build: a single one not equipped first, then any not equipped, then any. Copies of one
     * build are alike, so a kit's copy is whichever has its build.
     */
    const ModStack* stackOfBuild(const std::vector<ModStack>& stacks, const std::uint32_t formId, const std::vector<std::uint32_t>& build)
    {
        const ModStack* found = nullptr;
        int foundRank = 3;
        for (const auto& stack : stacks) {
            auto mods = stack.target.attached;
            std::ranges::sort(mods);
            if (stack.formId != formId || mods != build) {
                continue;
            }
            const int rank = stack.equipped ? 2 : stack.count > 1 ? 1 : 0;
            if (rank < foundRank) {
                found = &stack;
                foundRank = rank;
            }
        }
        return found;
    }
}

namespace cheats_tools::areas::items
{
    /**
     * Registers the mods' actions, persistent as the item they change is the save's, each pending until the game has
     * made it: Attach, the Remove of a legendary effect, and Equip, which act on a carried item, `item` and its
     * `stack` (its place in the item's chain of stacks; -1 the equipped one, else the first), both targets, which
     * Attach's favorite and the last action leave out, so theirs goes on the held weapon or a worn piece. The Remove is
     * not a favorite, as no Remove is, nor is Equip, which acts on the item picked.
     */
    void registerModActions(ActionRegistry& registry)
    {
        const ParamDef item{ .name = "item", .type = ParamType::Form, .defaultValue = FormRef{}, .target = true };
        const ParamDef stack{ .name = "stack", .type = ParamType::Int, .defaultValue = -1, .target = true };
        registry.add({ .id = ATTACH_MOD,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "mod", .type = ParamType::Form }, item, stack },
            .run = attachMod,
            .pends = true,
            .describe = describeMod,
            .check = checkAttach });
        registry.add({ .id = REMOVE_LEGENDARY, .actionClass = ActionClass::Persistent, .params = { item, stack }, .run = removeLegendary, .pends = true, .favorite = false });
        registry.add({ .id = EQUIP, .actionClass = ActionClass::Persistent, .params = { item, stack }, .run = equip, .pends = true, .favorite = false });
    }

    /**
     * The object mods of the load order, read the first time they are asked for once the game's data is loaded, and kept
     * for the run, as the load order does not change. Null before the data is loaded. Game thread only.
     */
    const ModIndex* modIndex()
    {
        if (!g_modIndex && gameDataLoaded()) {
            g_modIndex = scanMods();
        }
        return g_modIndex ? &*g_modIndex : nullptr;
    }

    /**
     * The player's weapon and armor stacks, the held weapon first, then the worn pieces, then the others; none while no
     * player is loaded. Game thread only.
     */
    std::vector<ModStack> modStacks()
    {
        return stacksNow();
    }

    /**
     * Adds copies of an item to the player one at a time, each given mods of the index in order as Attach gives one
     * (writeStackMod), the first copy with its weapon's ammo where asked. A copy is found by its build (its set of mods), as the add
     * merges it into a stack alike and a write splits it off one: the build that grew after the add, then after each
     * write. A mod is skipped and counted where it is not in the load order (no place), does not fit the copy as built
     * so far (KitMod), or is not seen written; one its build has already is left. The copy is written as not equipped,
     * so a split leaves the equipped state where it was.
     */
    KitCopies addModdedCopies(RE::PlayerCharacter& player, RE::TESBoundObject& object, const int count, const std::vector<std::optional<std::size_t>>& mods, const bool withAmmo)
    {
        KitCopies made;
        const auto index = modIndex();
        for (int copy = 0; copy < count; ++copy) {
            const auto before = buildsOf(readStacks(player), object.formID);
            if (copy == 0 && withAmmo) {
                addItem(player, object, 1);
            } else {
                addToPlayer(player, object, 1);
            }
            ++made.copies;
            auto build = grownBuild(before, buildsOf(readStacks(player), object.formID), 0);
            for (const auto place : mods) {
                const auto stacks = readStacks(player);
                const auto stack = build && index ? stackOfBuild(stacks, object.formID, *build) : nullptr;
                const auto step = stack ? index->kitMod(stack->target, place) : KitMod::Skip;
                if (step == KitMod::Attached) {
                    continue;
                }
                const auto mod = step == KitMod::Attach ? RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(index->entries()[*place].formId) : nullptr;
                if (!mod) {
                    ++made.modsSkipped;
                    continue;
                }
                auto unequipped = *stack;
                unequipped.equipped = false;
                const auto builds = buildsOf(stacks, object.formID);
                const auto grown =
                    writeStackMod(player, object, unequipped, *mod, true) ? grownBuild(builds, buildsOf(readStacks(player), object.formID), mod->formID) : std::nullopt;
                if (!grown) {
                    logger::warn("Mods: kit copy {} of {:08X} did not take mod {:08X}", copy + 1, object.formID, mod->formID);
                    ++made.modsSkipped;
                    continue;
                }
                build = grown;
            }
        }
        return made;
    }
}
