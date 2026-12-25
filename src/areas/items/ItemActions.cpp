#include "ItemActions.h"

#include <algorithm>
#include <format>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include "Config.h"
#include "Inventory.h"
#include "ItemScan.h"
#include "areas/GameForms.h"
#include "areas/pointing/Aiming.h"
#include "areas/target/TargetActions.h"
#include "core/common/Texts.h"
#include "core/game/Inventory.h"
#include "core/game/Placing.h"
#include "core/game/PlayerNodes.h"
#include "search/Search.h"

using namespace cheats_tools::actions;
using cheats_tools::areas::items::addItem;
using cheats_tools::areas::pointing::Aimed;
using cheats_tools::items::ItemIndex;

namespace
{
    // the most of an item one Add gives
    constexpr int MAX_COUNT = 1'000'000;
    // the most one reference in the world holds: its count is 16 bits
    constexpr int MAX_PLACED_COUNT = (std::numeric_limits<std::int16_t>::max)();
    // how far over the spot pointed at an item is placed, in game units, to fall on it
    constexpr float DROP_HEIGHT = 10.0f;

    bool g_gameDataLoaded = false;

    // the load order's items, read on a worker from the first ask on
    f4cf::common::BackgroundRead<ItemIndex> g_items([] {
        return [forms = cheats_tools::areas::items::itemForms()] {
            return cheats_tools::areas::items::scanItems(forms);
        };
    });

    /**
     * What holds items where the player pointed: a container, or an actor, a dead one too; null for anything else.
     */
    RE::TESObjectREFR* holderOf(const Aimed& aimed)
    {
        const auto base = aimed.reference ? aimed.reference->GetObjectReference() : nullptr;
        return base && (aimed.reference->As<RE::Actor>() || base->As<RE::TESObjectCONT>()) ? aimed.reference.get() : nullptr;
    }

    /**
     * Adds an amount of an item where the player pointed: to the container's or the actor's inventory, else to the world
     * at the spot, as one reference with the amount as its count, as a stack the player drops. Without the ammo that comes
     * with a weapon in Add.
     */
    ActionResult addWhere(const Aimed& aimed, RE::TESBoundObject& object, const std::string& name, const int asked)
    {
        if (const auto holder = holderOf(aimed)) {
            const int count = asked;
            const auto have = f4cf::game::addToInventory(*holder, object, static_cast<std::uint32_t>(count));
            const auto holderName = cheats_tools::areas::target::nameOfReference(*holder);
            logger::info("Items: added {} x {} ({:08X}) to {} ({:08X}), which has {}", count, name, object.formID, holderName, holder->formID, have);
            auto result = ActionResult::done(common::formatText("items.addTo.doneHolder", count, name, holderName, have));
            result.data = { { "name", name }, { "count", count }, { "holder", std::format("{:08X}", holder->formID) }, { "have", static_cast<int>(have) } };
            return result;
        }
        const auto player = f4cf::game::getLoadedPlayer();
        const auto handle = player ? f4cf::game::placeInWorld(object, aimed.position + RE::NiPoint3(0.0f, 0.0f, DROP_HEIGHT), player->data.angle.z) : RE::ObjectRefHandle();
        const auto reference = handle.get();
        if (!reference) {
            return ActionResult::failed(common::formatText("items.addTo.notPlaced", name));
        }
        const int count = (std::min)(asked, MAX_PLACED_COUNT);
        if (count > 1 && reference->extraList) {
            reference->extraList->SetCount(static_cast<std::int16_t>(count));
        }
        logger::info("Items: placed {} x {} ({:08X}) as {:08X}", count, name, object.formID, reference->formID);
        auto result = ActionResult::done(common::formatText("items.addTo.donePlaced", count, name));
        result.data = { { "name", name }, { "count", count }, { "reference", std::format("{:08X}", reference->formID) } };
        return result;
    }

    /**
     * Whether a run's `to` is where the player points; none where it is neither that nor the inventory.
     */
    std::optional<bool> isToPointed(const Params& params)
    {
        const auto& to = params.getString(cheats_tools::areas::items::TO_PARAM);
        if (to == cheats_tools::areas::items::TO_POINTED) {
            return true;
        }
        return to == cheats_tools::areas::items::TO_INVENTORY ? std::optional(false) : std::nullopt;
    }

    ActionResult unknownTo(const Params& params)
    {
        return ActionResult::refused(common::formatText("items.addTo.unknown", params.getString(cheats_tools::areas::items::TO_PARAM)));
    }

    /**
     * Adds an item of the index, by its plugin and local form ID, in an amount: to the player, a weapon with its ammo
     * (addItem), or, once they point, to what they point at (addWhere).
     */
    ActionResult add(const Params& params)
    {
        const auto& ref = params.getForm("item");
        const int count = params.getInt("count");
        if (count < 1 || count > MAX_COUNT) {
            return ActionResult::refused(common::formatText("items.add.badCount", MAX_COUNT));
        }
        const auto player = f4cf::game::getLoadedPlayer();
        const auto index = cheats_tools::areas::items::itemIndex(common::Await::Yes);
        if (!player || !index) {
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
        const std::string name(index->name(*place));
        const auto toPointed = isToPointed(params);
        if (!toPointed) {
            return unknownTo(params);
        }
        if (*toPointed) {
            return cheats_tools::areas::pointing::aim(
                { .waiting = common::formatText("items.addTo.waiting", name), .press = "pointing.press.add", .then = [object, name, count](const Aimed& aimed) {
                     return addWhere(aimed, *object, name, count);
                 } });
        }

        const auto added = addItem(*player, *object, static_cast<std::uint32_t>(count));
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
        const auto index = cheats_tools::areas::items::itemIndex(common::Await::No);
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
     * query, as its Each of the n listed row does, a weapon with its ammo as Add gives it; to the player, or to the
     * container or the actor they point at. Refused for nothing listed, for more than MAX_ADD_EACH, and for a spot of the
     * world, which is no place for so many things.
     */
    ActionResult addEach(const Params& params)
    {
        using cheats_tools::areas::items::MAX_ADD_EACH;
        const int count = params.getInt("count");
        if (count < 1 || count > MAX_COUNT) {
            return ActionResult::refused(common::formatText("items.add.badCount", MAX_COUNT));
        }
        const auto player = f4cf::game::getLoadedPlayer();
        const auto index = cheats_tools::areas::items::itemIndex(common::Await::Yes);
        if (!player || !index) {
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
        const auto toPointed = isToPointed(params);
        if (!toPointed) {
            return unknownTo(params);
        }
        std::vector<RE::TESBoundObject*> objects;
        for (const auto place : listed) {
            if (const auto object = RE::TESForm::GetFormByID<RE::TESBoundObject>(index->entries()[place].formId)) {
                objects.push_back(object);
            }
        }
        if (*toPointed) {
            return cheats_tools::areas::pointing::aim({ .waiting = common::pluralText("items.addTo.waitingEach", objects.size(), objects.size()),
                .press = "pointing.press.add",
                .then = [objects, count](const Aimed& aimed) {
                    const auto holder = holderOf(aimed);
                    if (!holder) {
                        return ActionResult::refused(common::text("items.addTo.eachNoHolder"));
                    }
                    for (const auto object : objects) {
                        f4cf::game::addToInventory(*holder, *object, static_cast<std::uint32_t>(count));
                    }
                    const auto holderName = cheats_tools::areas::target::nameOfReference(*holder);
                    logger::info("Items: added {} each of {} items to {} ({:08X})", count, objects.size(), holderName, holder->formID);
                    auto result = ActionResult::done(common::pluralText("items.addTo.doneEach", objects.size(), count, objects.size(), holderName));
                    result.data = { { "count", count }, { "items", static_cast<int>(objects.size()) }, { "holder", std::format("{:08X}", holder->formID) } };
                    return result;
                } });
        }
        for (const auto object : objects) {
            addItem(*player, *object, static_cast<std::uint32_t>(count));
        }
        const auto added = static_cast<int>(objects.size());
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
        const ParamDef to{ .name = TO_PARAM, .type = ParamType::String, .defaultValue = std::string(TO_INVENTORY) };
        registry.add({ .id = ADD,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "item", .type = ParamType::Form }, { .name = "count", .type = ParamType::Int, .defaultValue = 1 }, to },
            .run = add,
            .pends = true,
            .describe = describeItem });
        registry.add({ .id = ADD_EACH,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "source", .type = ParamType::String, .defaultValue = std::string("all") },
                { .name = "type", .type = ParamType::String, .defaultValue = std::string("all") },
                { .name = "query", .type = ParamType::String, .defaultValue = std::string() },
                { .name = "slot", .type = ParamType::Int, .defaultValue = 0 },
                { .name = "count", .type = ParamType::Int, .defaultValue = 1 },
                to },
            .run = addEach,
            .pends = true,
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
    const ItemIndex* itemIndex(const common::Await await)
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
        const auto player = f4cf::game::getLoadedPlayer();
        const auto object = RE::TESForm::GetFormByID<RE::TESBoundObject>(formId);
        return player && object ? static_cast<int>(player->GetInventoryObjectCount(object)) : 0;
    }
}
