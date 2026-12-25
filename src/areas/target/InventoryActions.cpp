#include "InventoryActions.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <utility>

#include "PickedActor.h"
#include "TargetActions.h"
#include "areas/items/ItemScan.h"
#include "core/common/Texts.h"
#include "core/game/Equipping.h"
#include "core/game/Forms.h"
#include "core/game/GameUtils.h"
#include "core/game/Inventory.h"
#include "core/game/PowerArmor.h"
#include "search/Search.h"
#include "tool/QueryArgs.h"

using cheats_tools::items::ItemType;
using f4cf::game::InventoryStack;
using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::target::CarriedItem;
    using cheats_tools::areas::target::pickedActor;
    using cheats_tools::areas::target::pickedName;
    using cheats_tools::areas::target::pickedReference;

    // how long the game, which equips on a later frame, may take to
    constexpr std::chrono::milliseconds EQUIP_TIMEOUT{ 3000 };

    /**
     * What a stack is called: the name the player sees, else its item's editor ID, else its form ID.
     */
    std::string nameOf(const InventoryStack& stack)
    {
        if (auto name = stack.getName(); !name.empty()) {
            return name;
        }
        const auto id = stack.object->GetFormEditorID();
        return id && *id ? std::string(id) : std::format("{:08X}", stack.object->GetFormID());
    }

    /**
     * Whether an actor can be told to equip a stack: a weapon or armor, and no power armor piece, which goes on a frame.
     */
    bool isEquippable(const InventoryStack& stack)
    {
        const auto type = stack.object->GetFormType();
        return (type == RE::ENUM_FORM_ID::kWEAP || type == RE::ENUM_FORM_ID::kARMO) && !f4cf::game::isPowerArmorPiece(*stack.object);
    }

    std::optional<std::vector<CarriedItem>> readItems()
    {
        const auto reference = pickedReference();
        if (!reference) {
            return std::nullopt;
        }
        const auto actor = pickedActor();
        const bool equips = actor && !f4cf::game::isDead(*actor);
        std::vector<CarriedItem> items;
        for (const auto& stack : f4cf::game::getInventoryStacks(*reference)) {
            const auto plugin = f4cf::game::getPluginForm(*stack.object);
            items.push_back({ .formId = stack.object->GetFormID(),
                .stack = static_cast<int>(stack.index),
                .type = cheats_tools::areas::items::itemTypeOf(*stack.object).value_or(ItemType::Misc),
                .name = nameOf(stack),
                .plugin = plugin ? plugin->plugin : std::string(),
                .count = static_cast<int>(stack.count),
                .equipped = stack.isEquipped(),
                .equippable = equips && isEquippable(stack),
                .quest = stack.isQuestItem() });
        }
        return items;
    }

    /**
     * The stack an action's parameters name, which the pick may carry no more.
     */
    std::optional<InventoryStack> stackOf(RE::TESObjectREFR& reference, const Params& params)
    {
        const auto formId = cheats_tools::search::formIdQuery(params.getString(cheats_tools::areas::target::ITEM_PARAM));
        const auto object = formId ? RE::TESForm::GetFormByID<RE::TESBoundObject>(*formId) : nullptr;
        if (!object) {
            return std::nullopt;
        }
        const auto stacks = f4cf::game::getInventoryStacks(reference, *object);
        const auto found = std::ranges::find(stacks, static_cast<std::uint32_t>(params.getInt(cheats_tools::areas::target::STACK_PARAM)), &InventoryStack::index);
        return found == stacks.end() ? std::nullopt : std::optional(*found);
    }

    /**
     * Has the picked actor hold or wear a stack it carries, pending until it does: the game equips on a later frame. An
     * actor in a fight may take another weapon again, as it picks the best it has.
     */
    ActionResult equipItem(const Params& params)
    {
        if (const auto why = cheats_tools::areas::target::whyNotActor(cheats_tools::areas::target::Needs::Alive); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto actor = pickedActor();
        const auto name = pickedName();
        const auto stack = stackOf(*actor, params);
        if (!stack) {
            return ActionResult::refused(common::formatText("inventory.gone", name));
        }
        const auto item = nameOf(*stack);
        if (!isEquippable(*stack)) {
            return ActionResult::refused(common::formatText("inventory.equip.cannot", item));
        }
        if (!f4cf::game::equipStack(*actor, *stack)) {
            return ActionResult::failed(common::formatText("inventory.equip.failed", name, item));
        }
        logger::info("Target: {} ({:08X}) told to equip {} ({:08X})", name, actor->GetFormID(), item, stack->object->GetFormID());
        return ActionResult::pendingUntil(
            common::formatText("target.waiting", name),
            [handle = actor->GetActorHandle(), object = stack->object, name, item]() -> std::optional<ActionResult> {
                const auto wearer = handle.get();
                if (!wearer || !std::ranges::any_of(f4cf::game::getInventoryStacks(*wearer, *object), &InventoryStack::isEquipped)) {
                    return std::nullopt;
                }
                return ActionResult::done(common::formatText("inventory.equip.done", name, item));
            },
            EQUIP_TIMEOUT,
            [name, item] {
                return ActionResult::failed(common::formatText("inventory.equip.failed", name, item));
            });
    }

    /**
     * Destroys a stack the pick carries, the whole of it, unless a quest holds it.
     */
    ActionResult removeItem(const Params& params)
    {
        const auto reference = pickedReference();
        if (!reference) {
            return ActionResult::refused(common::text("target.pickFirst"));
        }
        const auto name = pickedName();
        const auto stack = stackOf(*reference, params);
        if (!stack) {
            return ActionResult::refused(common::formatText("inventory.gone", name));
        }
        const auto item = nameOf(*stack);
        if (stack->isQuestItem()) {
            return ActionResult::refused(common::formatText("target.delete.quest", item));
        }
        f4cf::game::removeStack(*reference, *stack);
        const auto left = f4cf::game::getInventoryStacks(*reference, *stack->object);
        if (std::ranges::any_of(left, [&](const InventoryStack& other) {
                return other.isSameStack(*stack);
            })) {
            return ActionResult::failed(common::formatText("inventory.remove.failed", name, item));
        }
        logger::info("Target: {} x {} ({:08X}) removed from {} ({:08X})", stack->count, item, stack->object->GetFormID(), name, reference->GetFormID());
        return ActionResult::done(common::formatText("inventory.remove.done", item, stack->count, name));
    }
}

namespace cheats_tools::areas::target
{
    void registerInventoryActions(ActionRegistry& registry)
    {
        const auto add = [&registry](const char* id, ActionResult (*run)(const Params&), const bool pends) {
            registry.add({ .id = id,
                .actionClass = ActionClass::Persistent,
                .params = { { .name = ITEM_PARAM, .type = ParamType::String }, { .name = STACK_PARAM, .type = ParamType::Int } },
                .run = run,
                .pends = pends,
                .favorite = false,
                .recent = false });
        };
        add(EQUIP_ITEM, equipItem, true);
        add(REMOVE_ITEM, removeItem, false);
    }

    /**
     * Target » Inventory over the game.
     */
    InventoryHost inventoryHost(ui::RowRunner run)
    {
        return { .picked =
                     [] {
                         const auto reference = pickedReference();
                         return reference ? reference->GetFormID() : 0u;
                     },
            .items = readItems,
            .run = std::move(run) };
    }

    /**
     * For devbench's `targetInventory`: the stacks the pick carries that a query finds.
     */
    json readInventory(const json& args)
    {
        const auto carried = readItems();
        if (!carried) {
            return { { "error", "nothing is picked" } };
        }
        const search::SearchQuery query(tool::textArg(args, "query", ""));
        const auto limit = tool::limitArg(args, 1000);
        std::size_t total = 0;
        auto items = json::array();
        for (const auto& item : *carried) {
            if ((!query.empty() && !search::matches(query, search::FoldedName(item.name))) || ++total > limit) {
                continue;
            }
            items.push_back({ { "item", std::format("{:08X}", item.formId) },
                { "stack", item.stack },
                { "name", item.name },
                { "type", cheats_tools::items::itemTypeId(item.type) },
                { "count", item.count },
                { "equipped", item.equipped },
                { "equippable", item.equippable },
                { "quest", item.quest } });
        }
        return { { "of", pickedName() }, { "all", carried->size() }, { "total", total }, { "items", std::move(items) } };
    }
}
