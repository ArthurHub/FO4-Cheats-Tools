#include "StatEdits.h"

#include <algorithm>
#include <array>
#include <format>
#include <functional>
#include <limits>
#include <string>
#include <vector>

#include "Inventory.h"
#include "StatFields.h"
#include "areas/GameForms.h"
#include "areas/player/WeaponActions.h"
#include "core/common/Texts.h"
#include "core/game/Equipping.h"
#include "core/game/Inventory.h"
#include "core/game/PlayerNodes.h"
#include "tool/QueryArgs.h"

using json = nlohmann::json;
using namespace cheats_tools::actions;
using cheats_tools::areas::items::StatItem;
using cheats_tools::items::ItemEdits;
using cheats_tools::items::ItemSheet;
using cheats_tools::items::SettingValue;
using cheats_tools::items::StatDef;
using cheats_tools::items::StatPlace;
using f4cf::game::getHeldWeapon;
using f4cf::game::getLoadedPlayer;
using f4cf::game::HoldSteps;
using f4cf::game::SaveHolds;

namespace
{
    // the hold of every changed stat: no key of a text
    constexpr auto STATS_HOLD = "itemStats";

    /**
     * An item with changed stats. It keeps the item's own data alive, so they can be put back wherever the item is, and
     * what the game made of the gun as it was equipped, whose aim model has the changes to it.
     */
    struct EditedItem
    {
        StatItem item;
        ItemEdits edits;
    };

    SaveHolds* g_holds = nullptr;
    std::vector<EditedItem> g_edited;

    /**
     * Writes every changed stat, or puts each back to its value from before, the weapon cheats' own changes off them
     * meanwhile. The resistances and the weight the game keeps are worked out again.
     */
    void writeEdits(const bool changed)
    {
        cheats_tools::areas::player::withoutWeaponCheats([&] {
            for (const auto& [item, edits] : g_edited) {
                for (const auto& [id, edit] : edits.all()) {
                    writeStat(item, id, changed ? edit.value : edit.original);
                }
            }
        });
        if (const auto player = getLoadedPlayer()) {
            f4cf::game::refreshItemValues(*player);
        }
    }

    bool isAimStat(const std::string_view id)
    {
        const auto def = cheats_tools::items::statDef(id);
        return def && def->place == StatPlace::AimModel;
    }

    bool hasAimEdits(const ItemEdits& edits)
    {
        return std::ranges::any_of(edits.all(), [](const auto& edit) {
            return isAimStat(edit.first);
        });
    }

    /**
     * Each frame while a stat is changed: an item only this file still keeps is gone, sold or built anew by a mod
     * attached, and is forgotten; and a changed gun equipped again gets its spread and recoil on its new aim model.
     */
    void keepEdits()
    {
        std::erase_if(g_edited, [](const EditedItem& edited) {
            return edited.item.instance && edited.item.instance->QRefCount() == 1;
        });
        if (std::ranges::none_of(g_edited, hasAimEdits, &EditedItem::edits)) {
            return;
        }
        const auto player = getLoadedPlayer();
        const auto held = player ? getHeldWeapon(*player) : std::nullopt;
        for (auto& [item, edits] : g_edited) {
            const bool inHand = held && held->weapon == item.object && held->instance.get() == item.instance.get();
            if ((inHand ? held->equipped.get() : nullptr) == item.equipped.get()) {
                continue;
            }
            item.equipped = inHand ? held->equipped : RE::NiPointer<RE::EquippedWeaponData>();
            if (!item.equipped) {
                continue;
            }
            cheats_tools::areas::player::withoutWeaponCheats([&] {
                for (const auto& [id, edit] : edits.all()) {
                    if (isAimStat(id)) {
                        writeStat(item, id, edit.value);
                    }
                }
            });
        }
    }

    /**
     * The steps of the changed stats' hold: a load puts every one back, as a record's stays changed in memory, and
     * forgets them.
     */
    HoldSteps statSteps()
    {
        return { .apply =
                     [] {
                         writeEdits(true);
                         return true;
                     },
            .putBack =
                [] {
                    writeEdits(false);
                },
            .afterLoad =
                [] {
                    writeEdits(false);
                    g_edited.clear();
                },
            .keep = keepEdits };
    }

    /**
     * Changes what is held: every stat is put back, `change` changes the list, and those in it are written again.
     */
    void changeEdits(const std::function<void()>& change)
    {
        g_holds->release(STATS_HOLD);
        change();
        std::erase_if(g_edited, [](const EditedItem& edited) {
            return edited.edits.all().empty();
        });
        if (!g_edited.empty()) {
            g_holds->hold(STATS_HOLD, statSteps());
        }
    }

    EditedItem* editedOf(const StatItem& item)
    {
        const auto found = std::ranges::find_if(g_edited, [&](const EditedItem& edited) {
            return edited.item.object == item.object && edited.item.instance.get() == item.instance.get();
        });
        return found == g_edited.end() ? nullptr : &*found;
    }

    const ItemEdits* editsOf(const StatItem& item)
    {
        const auto edited = editedOf(item);
        return edited ? &edited->edits : nullptr;
    }

    /**
     * The item a run names, the weapon in hand where it names none.
     */
    std::optional<StatItem> itemOf(const Params& params, RE::PlayerCharacter& player)
    {
        const auto& ref = params.getForm("item");
        if (ref.plugin.empty()) {
            const auto held = getHeldWeapon(player);
            return held ? cheats_tools::areas::items::carriedItem(player, *held->weapon, -1) : std::nullopt;
        }
        const auto form = cheats_tools::areas::formOf(ref);
        const auto object = form ? form->As<RE::TESBoundObject>() : nullptr;
        return object ? cheats_tools::areas::items::carriedItem(player, *object, params.getInt("stack")) : std::nullopt;
    }

    /**
     * Why a run cannot act on a stat of an item, none where it can.
     */
    std::optional<ActionResult> refusalOf(const std::optional<StatItem>& item, const Params& params, const StatDef* def)
    {
        if (!item) {
            const auto& ref = params.getForm("item");
            return ActionResult::refused(
                ref.plugin.empty() ? common::text("statsPage.nothingHeld") : common::formatText("items.mods.notCarried", std::format("0x{:X}", ref.localId), ref.plugin));
        }
        const auto& id = params.getString("stat");
        if (!def || !readStatOf(*item, id)) {
            return ActionResult::refused(common::formatText("statsPage.noStat", item->name, id));
        }
        return std::nullopt;
    }

    /**
     * Changes a stat of an item in the game, from the next shot or hit on, until it is put back, or a load puts it back.
     */
    ActionResult setStat(const Params& params)
    {
        const auto player = getLoadedPlayer();
        if (!player) {
            return ActionResult::refused(common::text("player.noGame"));
        }
        const auto item = itemOf(params, *player);
        const auto& id = params.getString("stat");
        const auto def = cheats_tools::items::statDef(id);
        if (auto refusal = refusalOf(item, params, def)) {
            return *refusal;
        }
        const auto name = statName(*item, id);
        if (isAimStat(id) && !item->aimModel()) {
            return ActionResult::refused(common::formatText("statsPage.notInHand", name, item->name));
        }
        const auto& text = params.getString(VALUE_PARAM);
        const auto input = cheats_tools::items::readStat(*def, text);
        if (!input.value) {
            return ActionResult::refused(input.limits ? common::formatText("world.value.range", name, def->min, def->max) : common::formatText("settings.badValue", text, name));
        }
        changeEdits([&] {
            auto edited = editedOf(*item);
            if (!edited) {
                edited = &g_edited.emplace_back(EditedItem{ .item = *item });
            }
            edited->item = *item;
            const auto now = *readStatOf(*item, id);
            logger::info("Stats: {} of {} ({:08X}, {}) set from {} to {}",
                id,
                item->name,
                item->object->GetFormID(),
                item->instance ? "its own data" : "its record",
                cheats_tools::settings::valueText(now),
                text);
            edited->edits.set(id, now, *input.value);
        });
        auto result = ActionResult::done(common::formatText("statsPage.set", name, item->name, text));
        result.data = { { "value", text } };
        return result;
    }

    /**
     * Puts a changed stat of an item back to its value from before.
     */
    ActionResult resetStat(const Params& params)
    {
        const auto player = getLoadedPlayer();
        if (!player) {
            return ActionResult::refused(common::text("player.noGame"));
        }
        const auto item = itemOf(params, *player);
        const auto& id = params.getString("stat");
        if (auto refusal = refusalOf(item, params, cheats_tools::items::statDef(id))) {
            return *refusal;
        }
        const auto edited = editedOf(*item);
        const auto edit = edited ? edited->edits.find(id) : nullptr;
        if (!edit) {
            return ActionResult::refused(common::formatText("statsPage.notChanged", statName(*item, id), item->name));
        }
        const auto text = cheats_tools::settings::valueText(edit->original);
        changeEdits([&] {
            edited->edits.reset(id);
        });
        logger::info("Stats: {} of {} put back to {}", id, item->name, text);
        auto result = ActionResult::done(common::formatText("statsPage.reset", statName(*item, id), item->name, text));
        result.data = { { "value", text } };
        return result;
    }

    json valueJson(const SettingValue& value)
    {
        return std::visit(
            [](const auto& of) {
                return json(of);
            },
            value);
    }

    json itemJson(const StatItem& item)
    {
        const auto sheet = readSheet(item, editsOf(item));
        auto stats = json::array();
        for (const auto& row : sheet.stats) {
            stats.push_back({ { "id", row.id },
                { "name", row.name.empty() ? common::text("stat." + row.id) : row.name },
                { "value", valueJson(row.value) },
                { "start", row.start ? valueJson(*row.start) : json(nullptr) },
                { "readOnly", row.readOnly } });
        }
        return { { "name", item.name },
            { "form", std::format("{:08X}", item.object->GetFormID()) },
            { "ownData", sheet.ownData },
            { "inHand", item.aimModel() != nullptr },
            { "ammo", sheet.ammo },
            { "projectile", sheet.projectile },
            { "mods", sheet.mods },
            { "shotsPerSecond", sheet.shotsPerSecond },
            { "stats", std::move(stats) } };
    }
}

namespace cheats_tools::areas::items
{
    /**
     * The change of an item's stat, on while any item has one changed, and a stat's way back. Neither is a favorite or
     * run again, as a value set is one of the moment.
     */
    void registerStatActions(ActionRegistry& registry, SaveHolds& holds)
    {
        g_holds = &holds;
        const ParamDef stat{ .name = "stat", .type = ParamType::String };
        const ParamDef item{ .name = "item", .type = ParamType::Form, .defaultValue = FormRef{}, .target = true };
        const ParamDef stack{ .name = "stack", .type = ParamType::Int, .defaultValue = -1, .target = true };
        registry.add({ .id = SET_STAT,
            .actionClass = ActionClass::Temporary,
            .params = { stat, { .name = VALUE_PARAM, .type = ParamType::String }, item, stack },
            .run = setStat,
            .favorite = false,
            .recent = false,
            .isOn =
                [] {
                    return !g_edited.empty();
                },
            .turnOff =
                [] {
                    g_holds->release(STATS_HOLD);
                    g_edited.clear();
                    logger::info("Stats: every changed stat put back");
                    return ActionResult::done(common::text("statsPage.off"));
                },
            .onName =
                [] {
                    return g_edited.size() == 1 ? common::formatText("statsPage.onName", g_edited.front().item.name)
                                                : common::pluralText("statsPage.onNames", g_edited.size(), g_edited.size());
                } });
        registry.add({ .id = RESET_STAT, .actionClass = ActionClass::Persistent, .params = { stat, item, stack }, .run = resetStat, .favorite = false, .recent = false });
    }

    /**
     * The stats of an item the player carries, by its form ID and its place in its chain of stacks; none where the player
     * carries it no more.
     */
    std::optional<ItemSheet> itemSheet(const std::uint32_t formId, const int stack)
    {
        const auto player = getLoadedPlayer();
        const auto object = player ? RE::TESForm::GetFormByID<RE::TESBoundObject>(formId) : nullptr;
        const auto item = object ? carriedItem(*player, *object, stack) : std::nullopt;
        return item ? std::optional(readSheet(*item, editsOf(*item))) : std::nullopt;
    }

    /**
     * The stats changed, a line each for a snapshot: "damage of Combat Rifle (000DF42E), 60 from 33".
     */
    std::vector<std::string> statEditLines()
    {
        std::vector<std::string> lines;
        for (const auto& [item, edits] : g_edited) {
            for (const auto& [id, edit] : edits.all()) {
                lines.push_back(std::format("{} of {} ({:08X}), {} from {}",
                    id,
                    item.name,
                    item.object->GetFormID(),
                    cheats_tools::settings::valueText(edit.value),
                    cheats_tools::settings::valueText(edit.original)));
            }
        }
        return lines;
    }

    /**
     * devbench's `itemStats`: an item's stats as Items » Stats shows them, the weapon in hand's with no form given, every
     * item with a stat changed, and what the game makes of the player's items: the worn armor's rating and the weight.
     */
    json statsQuery(const json& args)
    {
        const auto player = getLoadedPlayer();
        if (!player) {
            return { { "error", "no game is loaded" } };
        }
        const auto text = tool::textArg(args, "form", "");
        const auto held = getHeldWeapon(*player);
        const auto object = text.empty() ? (held ? static_cast<RE::TESBoundObject*>(held->weapon) : nullptr)
                                         : RE::TESForm::GetFormByID<RE::TESBoundObject>(static_cast<std::uint32_t>(std::stoul(text, nullptr, 16)));
        const int stack = args.contains("stack") && args["stack"].is_number_integer() ? args["stack"].get<int>() : -1;
        const auto item = object ? carriedItem(*player, *object, stack) : std::nullopt;
        auto edited = json::array();
        for (const auto& [changed, edits] : g_edited) {
            json changes;
            for (const auto& [id, edit] : edits.all()) {
                changes[id] = { { "from", valueJson(edit.original) }, { "to", valueJson(edit.value) } };
            }
            edited.push_back({ { "name", changed.name }, { "form", std::format("{:08X}", changed.object->GetFormID()) }, { "changes", std::move(changes) } });
        }
        return { { "item", item ? itemJson(*item) : json(nullptr) },
            { "edited", std::move(edited) },
            { "applied", g_holds && g_holds->isApplied(STATS_HOLD) },
            { "armorRating", player->CalcArmorRating() },
            { "carried", player->GetWeightInContainer() } };
    }
}
