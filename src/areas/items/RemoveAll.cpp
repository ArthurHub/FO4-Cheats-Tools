#include "RemoveAll.h"

#include <array>
#include <format>
#include <string>
#include <vector>

#include "Inventory.h"
#include "ItemScan.h"
#include "core/common/Texts.h"
#include "core/game/FormIds.h"
#include "core/game/Forms.h"
#include "core/game/Inventory.h"

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::items::KeepReason;

    // the Pip-Boy, Fallout4.esm's armor 0x21B3B
    constexpr std::uint32_t PIP_BOY = 0x00021B3B;

    // the keyword of power armor pieces
    constexpr std::string_view POWER_ARMOR_KEYWORD = "ArmorTypePower";

    /**
     * A stack of the player's inventory and why Remove every item keeps it.
     */
    struct ReadStack
    {
        f4cf::game::InventoryStack stack;
        KeepReason keep = KeepReason::None;
    };

    /**
     * Every stack of the player's inventory, item by item and each item's stacks in their order, with the keep rule's
     * answer: an item is not playable by its record's flag or by having no name, as scripts' tokens are, a holotape by its
     * record type.
     */
    std::vector<ReadStack> readStacks(RE::PlayerCharacter& player)
    {
        std::vector<ReadStack> stacks;
        for (auto& stack : f4cf::game::getInventoryStacks(player)) {
            const auto& object = *stack.object;
            const auto keywords = object.As<RE::BGSKeywordForm>();
            const auto keep = cheats_tools::items::keepReason({ .pipBoy = object.GetFormID() == PIP_BOY,
                .quest = stack.isQuestItem(),
                .playable = !cheats_tools::areas::items::flaggedNotPlayable(object) && !RE::TESFullName::GetFullName(object, false).empty(),
                .holotape = object.GetFormType() == RE::ENUM_FORM_ID::kNOTE,
                .worn = stack.isEquipped(),
                .powerArmor = keywords && keywords->HasKeywordString(POWER_ARMOR_KEYWORD) });
            stacks.push_back({ .stack = std::move(stack), .keep = keep });
        }
        return stacks;
    }

    /**
     * The kept stacks' items as the result says them, "the Pip-Boy, 3 quest items and 2 others", by reason; empty when
     * none is kept.
     */
    std::string keptText(const std::uint32_t pipBoy, const std::uint32_t quest, const std::uint32_t holotapes, const std::uint32_t powerArmor, const std::uint32_t others)
    {
        std::vector<std::string> parts;
        if (pipBoy > 0) {
            parts.push_back(common::text("items.removeAll.keptPipBoy"));
        }
        if (quest > 0) {
            parts.push_back(common::pluralText("items.removeAll.keptQuest", quest, quest));
        }
        if (holotapes > 0) {
            parts.push_back(common::pluralText("items.removeAll.keptHolotapes", holotapes, holotapes));
        }
        if (powerArmor > 0) {
            parts.push_back(common::pluralText("items.removeAll.keptPowerArmor", powerArmor, powerArmor));
        }
        if (others > 0) {
            parts.push_back(common::pluralText("items.removeAll.keptOthers", others, others));
        }
        std::string text;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            text += i == 0 ? "" : i + 1 == parts.size() ? " " + common::text("items.removeAll.keptLast") + " " : ", ";
            text += parts[i];
        }
        return text;
    }

    /**
     * Remove every item: destroys each stack of the player's inventory that the keep rule does not keep, worn ones and
     * caps too, one stack at a time with TESObjectREFR::RemoveItem (virtual 0x6D) and the stack's place in its item's
     * chain, from each item's last stack to its first so the places still to remove hold. Then reads the inventory again:
     * a stack the rule removes that is still there fails the result.
     */
    ActionResult removeAll(const Params&)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->inventoryList) {
            return ActionResult::refused(common::text("items.removeAll.noPlayer"));
        }

        const auto stacks = readStacks(*player);
        std::uint32_t removedStacks = 0;
        std::uint32_t removedItems = 0;
        std::array<std::uint32_t, 6> kept{};
        for (auto it = stacks.rbegin(); it != stacks.rend(); ++it) {
            const auto& stack = it->stack;
            if (it->keep != KeepReason::None) {
                kept[std::to_underlying(it->keep)] += stack.count;
                continue;
            }
            RE::TESObjectREFR::RemoveItemData data(stack.object, static_cast<std::int32_t>(stack.count));
            data.stackData.push_back(stack.index);
            data.reason = RE::ITEM_REMOVE_REASON::kNone;
            player->RemoveItem(data);
            ++removedStacks;
            removedItems += stack.count;
        }

        std::uint32_t left = 0;
        for (const auto& [stack, keep] : readStacks(*player)) {
            if (keep == KeepReason::None) {
                logger::warn("Remove every item: {} x {} ({:08X}) is still there", stack.count, cheats_tools::areas::items::itemName(*stack.object), stack.object->GetFormID());
                ++left;
            }
        }

        using enum KeepReason;
        const auto keptPart = keptText(kept[std::to_underlying(PipBoy)],
            kept[std::to_underlying(Quest)],
            kept[std::to_underlying(Holotape)],
            kept[std::to_underlying(PowerArmor)],
            kept[std::to_underlying(NotPlayable)]);
        auto message = removedStacks > 0 ? common::formatText("items.removeAll.done",
                                               common::pluralText("items.removeAll.items", removedItems, removedItems),
                                               common::pluralText("items.removeAll.stacks", removedStacks, removedStacks))
                                         : common::text("items.removeAll.nothing");
        if (!keptPart.empty()) {
            message += " " + common::formatText("items.removeAll.kept", keptPart);
        }
        if (left > 0) {
            message += " " + common::pluralText("items.removeAll.left", left, left);
        }
        logger::info("Remove every item: {}", message);

        auto result = left > 0 ? ActionResult::failed(message) : ActionResult::done(message);
        result.data = { { "removedStacks", static_cast<int>(removedStacks) },
            { "removedItems", static_cast<int>(removedItems) },
            { "pipBoy", static_cast<int>(kept[std::to_underlying(PipBoy)]) },
            { "quest", static_cast<int>(kept[std::to_underlying(Quest)]) },
            { "notPlayable", static_cast<int>(kept[std::to_underlying(NotPlayable)]) },
            { "holotape", static_cast<int>(kept[std::to_underlying(Holotape)]) },
            { "powerArmor", static_cast<int>(kept[std::to_underlying(PowerArmor)]) },
            { "left", static_cast<int>(left) } };
        return result;
    }
}

namespace cheats_tools::areas::items
{
    /**
     * Registers Remove every item, destructive: the registry runs it only confirmed, and Save first saves before it;
     * its row runs it at once, confirmed, with no question, its red button saying what it is.
     */
    void registerRemoveAction(ActionRegistry& registry)
    {
        registry.add({ .id = REMOVE_ALL, .actionClass = ActionClass::Destructive, .run = removeAll, .ask = false });
    }

    /**
     * Every stack of the player's inventory with why Remove every item keeps it, for devbench's `inventory`: the item's
     * name, its plugin (the one that defines it, in UTF-8) and form ID within it, its record type, the count and whether it is
     * worn. Empty without a player.
     */
    std::vector<cheats_tools::items::ListedStack> playerStacks()
    {
        std::vector<cheats_tools::items::ListedStack> listed;
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return listed;
        }
        for (const auto& [stack, keep] : readStacks(*player)) {
            const auto formId = stack.object->GetFormID();
            const auto plugin = f4cf::game::getPluginForm(*stack.object);
            listed.push_back({ .name = itemName(*stack.object),
                .plugin = plugin ? plugin->plugin : std::string(),
                .localId = f4cf::game::localFormId(formId),
                .type = stack.object->GetFormTypeString(),
                .count = stack.count,
                .worn = stack.isEquipped(),
                .keep = keep });
        }
        return listed;
    }
}
