#include "ItemActions.h"

#include <format>
#include <optional>
#include <utility>
#include <vector>

#include "Config.h"
#include "Inventory.h"
#include "ItemScan.h"
#include "areas/GameForms.h"
#include "core/common/Texts.h"
#include "items/GameText.h"
#include "search/Search.h"

using namespace cheats_tools::actions;
using cheats_tools::areas::items::addItem;
using cheats_tools::items::ItemIndex;

namespace
{
    // the most of an item one Add gives
    constexpr int MAX_COUNT = 1'000'000;

    bool g_gameDataLoaded = false;

    // the load order's items, read on a worker from the first ask on
    cheats_tools::areas::LoadOrderIndex<ItemIndex> g_items([] {
        return [forms = cheats_tools::areas::items::itemForms()] {
            return cheats_tools::areas::items::scanItems(forms);
        };
    });

    /**
     * Adds an item of the index, by its plugin and local form ID, in an amount, a weapon with its ammo (addItem).
     */
    ActionResult add(const Params& params)
    {
        const auto& ref = params.getForm("item");
        const int count = params.getInt("count");
        if (count < 1 || count > MAX_COUNT) {
            return ActionResult::refused(common::formatText("items.add.badCount", MAX_COUNT));
        }
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto index = cheats_tools::areas::items::itemIndex(cheats_tools::areas::Await::Yes);
        if (!player || !player->loadedData || !index) {
            return ActionResult::refused(common::text("items.notRead"));
        }
        const auto place = index->findForm(ref.plugin, ref.localId);
        if (!place) {
            return ActionResult::refused(common::formatText("items.add.notFound", std::format("0x{:X}", ref.localId), ref.plugin));
        }
        const auto& entry = index->entries()[*place];
        const auto object = RE::TESForm::GetFormByID<RE::TESBoundObject>(entry.formId);
        if (!object) {
            return ActionResult::failed(common::formatText("items.add.noForm", std::format("{:08X}", entry.formId)));
        }

        const auto added = addItem(*player, *object, static_cast<std::uint32_t>(count));
        const std::string name(index->name(*place));
        logger::info("Items: added {} x {} ({:08X}), the player has {}", count, entry.name, entry.formId, added.have);
        auto result = ActionResult::done(added.ammoCount > 0 ? common::formatText("items.add.doneWithAmmo", count, name, added.ammoCount, added.ammoName, added.have)
                                                             : common::formatText("items.add.done", count, name, added.have));
        result.data = { { "name", name }, { "count", count }, { "have", static_cast<int>(added.have) } };
        if (added.ammoCount > 0) {
            result.data.emplace_back("ammo", added.ammoName);
            result.data.emplace_back("ammoCount", added.ammoCount);
            result.data.emplace_back("magazine", added.magazine);
        }
        return result;
    }

    /**
     * The item Add adds, as the browser names it (no sorting tag), else as the game does; empty where it is not in the game.
     */
    std::string describeItem(const Params& params)
    {
        const auto& ref = params.getForm("item");
        const auto index = cheats_tools::areas::items::itemIndex(cheats_tools::areas::Await::No);
        if (const auto place = index ? index->findForm(ref.plugin, ref.localId) : std::nullopt) {
            return std::string(index->name(*place));
        }
        const auto form = cheats_tools::areas::formOf(ref);
        return form ? cheats_tools::areas::items::itemName(*form) : std::string();
    }

    /**
     * What Add each adds, by its type or group, its source, its slot and its query: "Each of Armor from Fallout4.esm,
     * 47 Eyes, “glasses”".
     */
    std::string describeEach(const Params& params)
    {
        const auto& sourceId = params.getString("source");
        const auto source = sourceId == "all" ? common::text("items.source.all") : sourceId;
        const auto& typeId = params.getString("type");
        const auto typeKey = (typeId.find('.') != std::string::npos ? "items.group." : "items.type.") + typeId;
        auto text = typeId == "all" ? common::formatText("favorites.describe.eachAll", source)
                                    : common::formatText("favorites.describe.each", common::Texts::get().has(typeKey) ? common::text(typeKey) : typeId, source);
        if (const auto slot = params.getInt("slot"); slot != 0) {
            text = common::formatText("favorites.describe.slot", text, common::text("items.slot." + std::to_string(slot)));
        }
        const auto& query = params.getString("query");
        return query.empty() ? text : common::formatText("favorites.describe.query", text, query);
    }

    /**
     * Adds an amount of every item the item browser lists for a source, a type, a slot (0 for any, else 30 to 61) and a
     * query, as its Each of the n listed row does, a weapon with its ammo as Add gives it. Refused for nothing listed
     * and for more than MAX_ADD_EACH.
     */
    ActionResult addEach(const Params& params)
    {
        using cheats_tools::areas::items::MAX_ADD_EACH;
        const int count = params.getInt("count");
        if (count < 1 || count > MAX_COUNT) {
            return ActionResult::refused(common::formatText("items.add.badCount", MAX_COUNT));
        }
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto index = cheats_tools::areas::items::itemIndex(cheats_tools::areas::Await::Yes);
        if (!player || !player->loadedData || !index) {
            return ActionResult::refused(common::text("items.notRead"));
        }
        const auto source = index->sourceById(params.getString("source"));
        const auto filter = index->filterById(params.getString("type"));
        if (!source || !filter) {
            return ActionResult::refused(common::formatText("items.each.unknown", params.getString("source"), params.getString("type")));
        }
        const int slot = params.getInt("slot");
        const auto firstSlot = cheats_tools::items::FIRST_BIPED_SLOT;
        if (slot != 0 && (slot < firstSlot || slot >= firstSlot + static_cast<int>(cheats_tools::items::BIPED_SLOTS))) {
            return ActionResult::refused(common::formatText("items.each.badSlot", slot));
        }
        const auto slotBit = slot == 0 ? std::nullopt : std::optional(static_cast<std::size_t>(slot - firstSlot));
        const auto listed = index->find(*source, *filter, cheats_tools::search::SearchQuery(params.getString("query")), slotBit);
        if (listed.empty()) {
            return ActionResult::refused(common::text("items.each.none"));
        }
        if (listed.size() > MAX_ADD_EACH) {
            return ActionResult::refused(common::formatText("items.each.tooMany", listed.size(), MAX_ADD_EACH));
        }
        int added = 0;
        for (const auto place : listed) {
            if (const auto object = RE::TESForm::GetFormByID<RE::TESBoundObject>(index->entries()[place].formId)) {
                addItem(*player, *object, static_cast<std::uint32_t>(count));
                ++added;
            }
        }
        logger::info("Items: added {} each of {} items", count, added);
        auto result = ActionResult::done(common::pluralText("items.each.done", added, count, added));
        result.data = { { "count", count }, { "items", added } };
        return result;
    }
}

namespace cheats_tools::areas::items
{
    /**
     * Registers the Items area's actions: Add and Add each, persistent, as what they add is the save's.
     */
    void registerItemActions(ActionRegistry& registry)
    {
        registry.add({ .id = ADD,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "item", .type = ParamType::Form }, { .name = "count", .type = ParamType::Int, .defaultValue = 1 } },
            .run = add,
            .describe = describeItem });
        registry.add({ .id = ADD_EACH,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "source", .type = ParamType::String, .defaultValue = std::string("all") },
                { .name = "type", .type = ParamType::String, .defaultValue = std::string("all") },
                { .name = "query", .type = ParamType::String, .defaultValue = std::string() },
                { .name = "slot", .type = ParamType::Int, .defaultValue = 0 },
                { .name = "count", .type = ParamType::Int, .defaultValue = 1 } },
            .run = addEach,
            .describe = describeEach });
    }

    /**
     * Told once the game's data is loaded, from which the items can be read.
     */
    void setGameDataLoaded()
    {
        g_gameDataLoaded = true;
    }

    /**
     * Whether the game's data is loaded, so its records can be read.
     */
    bool gameDataLoaded()
    {
        return g_gameDataLoaded;
    }

    /**
     * The items of the load order, read on a worker from the first ask once the game's data is loaded, and kept for the
     * run, as the load order does not change; listed as the config's [Items] says at each ask, so a change of it shows at
     * once. Null before the data is loaded, and while the worker reads it unless the ask waits. Game thread only.
     */
    const ItemIndex* itemIndex(const Await await)
    {
        if (!g_gameDataLoaded) {
            return nullptr;
        }
        const auto index = g_items.get(await);
        if (!index) {
            return nullptr;
        }
        index->setOptions({ .collapseSameNames = g_config.collapseSameNames,
            .hideData = g_config.hideDataItems,
            .hideTags = g_config.hideSortingTags,
            .obtainableOnly = g_config.obtainableOnly,
            .pluginsByName = g_config.pluginsByName });
        return index;
    }

    /**
     * How many of an item the player has, 0 with no player loaded. Game thread only.
     */
    int inventoryCount(const std::uint32_t formId)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto object = RE::TESForm::GetFormByID<RE::TESBoundObject>(formId);
        return player && player->loadedData && object ? static_cast<int>(player->GetInventoryObjectCount(object)) : 0;
    }
}
