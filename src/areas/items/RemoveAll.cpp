#include "RemoveAll.h"

#include <array>
#include <format>
#include <string>
#include <vector>

#include "Inventory.h"
#include "ItemScan.h"
#include "core/common/Texts.h"
#include "items/GameText.h"

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::items::KeepReason;

    // the Pip-Boy, Fallout4.esm's armor 0x21B3B
    constexpr std::uint32_t PIP_BOY = 0x00021B3B;

    // the keyword of power armor pieces
    constexpr std::string_view POWER_ARMOR_KEYWORD = "ArmorTypePower";

    /**
     * A stack of the player's inventory as read: its item, its place in the item's chain of stacks, its count, whether
     * it is worn, and why Remove every item keeps it.
     */
    struct ReadStack
    {
        RE::TESBoundObject* object = nullptr;
        std::uint32_t index = 0;
        std::uint32_t count = 0;
        bool worn = false;
        KeepReason keep = KeepReason::None;
    };

    /**
     * The power armor keyword, found by its editor ID among the data handler's keywords; null where it is not.
     */
    const RE::BGSKeyword* powerArmorKeyword()
    {
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            return nullptr;
        }
        for (const auto keyword : dataHandler->GetFormArray<RE::BGSKeyword>()) {
            if (keyword && _stricmp(keyword->formEditorID.c_str(), POWER_ARMOR_KEYWORD.data()) == 0) {
                return keyword;
            }
        }
        return nullptr;
    }

    /**
     * Every stack of the player's inventory, item by item and each item's stacks in their order, read under the
     * inventory's lock as RobCo PALM reads it on VR (TESObjectREFR::inventoryList at 0xF8). A quest item is told by
     * BGSInventoryItem::IsQuestObject with the stack's place (the VR address library's 823447 at 0x1AE3F0), not
     * playable by its record's flag or by having no name, as scripts' tokens are, a holotape by its record type.
     */
    std::vector<ReadStack> readStacks(RE::PlayerCharacter& player)
    {
        std::vector<ReadStack> stacks;
        if (!player.inventoryList) {
            return stacks;
        }
        const auto powerArmor = powerArmorKeyword();
        const RE::BSAutoReadLock lock{ player.inventoryList->rwLock };
        for (auto& item : player.inventoryList->data) {
            if (!item.object) {
                continue;
            }
            const auto keywords = item.object->As<RE::BGSKeywordForm>();
            const bool isPowerArmor = powerArmor && keywords && keywords->HasKeyword(powerArmor);
            const bool playable = !cheats_tools::areas::items::flaggedNotPlayable(*item.object) && !RE::TESFullName::GetFullName(*item.object, false).empty();
            std::uint32_t index = 0;
            for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
                const bool worn = stack->IsEquipped();
                const auto keep = cheats_tools::items::keepReason({ .pipBoy = item.object->GetFormID() == PIP_BOY,
                    .quest = item.IsQuestObject(static_cast<std::int32_t>(index)),
                    .playable = playable,
                    .holotape = item.object->GetFormType() == RE::ENUM_FORM_ID::kNOTE,
                    .worn = worn,
                    .powerArmor = isPowerArmor });
                stacks.push_back({ .object = item.object, .index = index, .count = stack->GetCount(), .worn = worn, .keep = keep });
            }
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
            if (it->keep != KeepReason::None) {
                kept[std::to_underlying(it->keep)] += it->count;
                continue;
            }
            RE::TESObjectREFR::RemoveItemData data(it->object, static_cast<std::int32_t>(it->count));
            data.stackData.push_back(it->index);
            data.reason = RE::ITEM_REMOVE_REASON::kNone;
            player->RemoveItem(data);
            ++removedStacks;
            removedItems += it->count;
        }

        std::uint32_t left = 0;
        for (const auto& stack : readStacks(*player)) {
            if (stack.keep == KeepReason::None) {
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
     * name, its plugin (the file that defines it, in UTF-8) and form ID within it, its record type, the count and whether it is
     * worn. Empty without a player.
     */
    std::vector<cheats_tools::items::ListedStack> playerStacks()
    {
        std::vector<cheats_tools::items::ListedStack> listed;
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return listed;
        }
        for (const auto& stack : readStacks(*player)) {
            const auto formId = stack.object->GetFormID();
            const auto file = stack.object->GetFile(0);
            const bool light = (formId & 0xFF000000) == 0xFE000000;
            listed.push_back({ .name = itemName(*stack.object),
                .plugin = file ? cheats_tools::items::gameTextToUtf8(file->filename) : std::string(),
                .localId = formId & (light ? 0x00000FFF : 0x00FFFFFF),
                .type = stack.object->GetFormTypeString(),
                .count = stack.count,
                .worn = stack.worn,
                .keep = stack.keep });
        }
        return listed;
    }
}
