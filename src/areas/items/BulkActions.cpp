#include "BulkActions.h"

#include <array>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "Config.h"
#include "Inventory.h"
#include "ItemActions.h"
#include "ItemKits.h"
#include "ModActions.h"
#include "core/common/Texts.h"
#include "items/GameText.h"

using namespace cheats_tools::actions;
using namespace cheats_tools::areas::items;
using cheats_tools::areas::Await;
using cheats_tools::items::ItemIndex;

namespace
{
    // the most of an item one bulk add gives
    constexpr int MAX_COUNT = 1'000'000;

    // the most magazines of ammo one add gives for a weapon
    constexpr int MAX_MAGAZINES = 1000;

    // Caps001, the game's bottle cap
    constexpr std::uint32_t CAPS_FORM_ID = 0x0000000F;

    // the 20 bobbleheads placed in the world by Fallout4.esm, whose index is 00: the references Cheat Terminal's
    // bobblehead terminal names (its fragment script's properties, read from CheatTerminal.esp)
    constexpr std::array<std::uint32_t, 20> BOBBLEHEAD_REFS{ 0x180A17,
        0x180A19,
        0x180A1B,
        0x180A1D,
        0x180A1F,
        0x180A23,
        0x180A27,
        0x180A28,
        0x180A2C,
        0x180A2D,
        0x180A2F,
        0x180A32,
        0x180A33,
        0x180A35,
        0x180A38,
        0x180A3B,
        0x180A3D,
        0x180A3F,
        0x180A42,
        0x180A43 };

    std::filesystem::path g_kitsFile;

    /**
     * The player and the item index, for a bulk add: the player loaded, and the items read.
     */
    struct Ready
    {
        RE::PlayerCharacter* player = nullptr;
        const ItemIndex* index = nullptr;

        explicit operator bool() const
        {
            return player && index;
        }
    };

    Ready ready()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto index = itemIndex(Await::Yes);
        return player && player->loadedData && index ? Ready{ .player = player, .index = index } : Ready{};
    }

    /**
     * The form of the item at a place of the index, as the game has it now.
     */
    RE::TESBoundObject* formAt(const ItemIndex& index, const std::size_t place)
    {
        return RE::TESForm::GetFormByID<RE::TESBoundObject>(index.entries()[place].formId);
    }

    /**
     * Adds an amount of every item of a type or group of the whole load order (ItemIndex::everyItem), each item of a
     * name. With `skipHad`, an item the player has is left as it is. Gives back how many it added and how many it left.
     */
    std::pair<int, int> addEvery(const Ready& at, const std::string_view filterId, const int count, const bool skipHad)
    {
        int added = 0;
        int had = 0;
        const auto filter = at.index->filterById(filterId);
        if (!filter) {
            return { added, had };
        }
        for (const auto place : at.index->everyItem(*filter)) {
            const auto object = formAt(*at.index, place);
            if (!object) {
                continue;
            }
            if (skipHad && at.player->GetInventoryObjectCount(object) > 0) {
                ++had;
                continue;
            }
            addToPlayer(*at.player, *object, static_cast<std::uint32_t>(count));
            ++added;
        }
        return { added, had };
    }

    /**
     * Refuses an amount out of 1 to `max`.
     */
    std::optional<ActionResult> badCount(const int count, const int max)
    {
        if (count < 1 || count > max) {
            return ActionResult::refused(common::formatText("items.add.badCount", max));
        }
        return std::nullopt;
    }

    /**
     * Adds an amount of every crafting component: the scrap item of each component of the load order.
     */
    ActionResult addComponents(const Params& params)
    {
        const int count = params.getInt("count");
        if (auto refused = badCount(count, MAX_COUNT)) {
            return *refused;
        }
        const auto at = ready();
        if (!at) {
            return ActionResult::refused(common::text("items.notRead"));
        }
        const auto [added, had] = addEvery(at, "misc.components", count, false);
        logger::info("Items: added {} each of {} components", count, added);
        auto result = ActionResult::done(common::pluralText("items.bulk.componentsDone", added, count, added));
        result.data = { { "count", count }, { "items", added } };
        return result;
    }

    /**
     * Adds an amount of caps.
     */
    ActionResult addCaps(const Params& params)
    {
        const int count = params.getInt("count");
        if (auto refused = badCount(count, MAX_COUNT)) {
            return *refused;
        }
        const auto player = RE::PlayerCharacter::GetSingleton();
        const auto caps = RE::TESForm::GetFormByID<RE::TESBoundObject>(CAPS_FORM_ID);
        if (!player || !player->loadedData || !caps) {
            return ActionResult::refused(common::text("items.notRead"));
        }
        const auto have = addToPlayer(*player, *caps, static_cast<std::uint32_t>(count));
        auto result = ActionResult::done(common::pluralText("items.bulk.capsDone", count, count, have));
        result.data = { { "count", count }, { "have", static_cast<int>(have) } };
        return result;
    }

    /**
     * Adds one of every key of the load order the player does not have, the DLC's and mods' while loaded.
     */
    ActionResult addKeys(const Params&)
    {
        const auto at = ready();
        if (!at) {
            return ActionResult::refused(common::text("items.notRead"));
        }
        const auto [added, had] = addEvery(at, "keys", 1, true);
        logger::info("Items: added {} keys, {} were had", added, had);
        auto result = ActionResult::done(common::pluralText("items.bulk.keysDone", added, added, had));
        result.data = { { "items", added }, { "had", had } };
        return result;
    }

    /**
     * Adds one of every magazine of the load order the player does not have, each issue. An added magazine gives its
     * perk at once, as one picked up (checked in the game).
     */
    ActionResult addMagazines(const Params&)
    {
        const auto at = ready();
        if (!at) {
            return ActionResult::refused(common::text("items.notRead"));
        }
        const auto [added, had] = addEvery(at, "books.magazines", 1, true);
        logger::info("Items: added {} magazines, {} were had", added, had);
        auto result = ActionResult::done(common::pluralText("items.bulk.magazinesDone", added, added, had));
        result.data = { { "items", added }, { "had", had } };
        return result;
    }

    /**
     * Whether a placed bobblehead was taken: picked up, it is deleted (checked in the game), or disabled. A reference
     * with no parent cell is not taken: one whose cell is not loaded has none, and it is picked up as any other.
     */
    bool isTaken(RE::TESObjectREFR& ref)
    {
        return ref.IsDeleted() || ref.IsDisabled();
    }

    /**
     * Has the player pick up every placed vanilla bobblehead not taken yet, from its cell, loaded or not, as Cheat
     * Terminal does: an added bobblehead gives no effect, which is the world reference's pickup script
     * (BobbleheadSPECIALscrip sets a stage of quest 0004A09E, BobbleheadSkillScript adds a perk), so the reference is
     * activated by the player, with TESObjectREFR::ActivateRef as RobCo PALM picks up a world item on VR (address
     * library 753531). The effect comes a frame later, from the script. A taken one is skipped, as activating it again
     * adds a second bobblehead.
     */
    ActionResult addBobbleheads(const Params&)
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->loadedData) {
            return ActionResult::refused(common::text("items.notRead"));
        }
        int added = 0;
        int taken = 0;
        int missing = 0;
        for (const auto formId : BOBBLEHEAD_REFS) {
            const auto ref = RE::TESForm::GetFormByID<RE::TESObjectREFR>(formId);
            if (!ref) {
                ++missing;
                continue;
            }
            if (isTaken(*ref)) {
                logger::debug("Items: bobblehead {:08X} was taken (deleted {}, disabled {})", formId, ref->IsDeleted(), ref->IsDisabled());
                ++taken;
                continue;
            }
            ref->ActivateRef(player, nullptr, 1, false, false, false);
            ++added;
        }
        logger::info("Items: picked up {} bobbleheads, {} were taken, {} missing", added, taken, missing);
        auto result = ActionResult::done(common::pluralText("items.bulk.bobbleheadsDone", added, added, taken));
        result.data = { { "items", added }, { "taken", taken }, { "missing", missing } };
        return result;
    }

    /**
     * The weapon in the player's hand and its instance, read under the equipped items' lock, as the framework reads
     * the equipped weapon (AIProcess::middleHigh->equippedItems at 0x290 on VR).
     */
    std::pair<RE::TESObjectWEAP*, RE::TESAmmo*> heldWeaponAmmo(RE::PlayerCharacter& player, int& magazine)
    {
        const auto middleHigh = player.currentProcess ? player.currentProcess->middleHigh : nullptr;
        if (!middleHigh) {
            return {};
        }
        const RE::BSAutoLock lock{ middleHigh->equippedItemsLock };
        for (const auto& equipped : middleHigh->equippedItems) {
            if (const auto weapon = equipped.item.object ? equipped.item.object->As<RE::TESObjectWEAP>() : nullptr) {
                const auto [ammo, size] = weaponAmmo(*weapon, equipped.item.instanceData.get());
                magazine = size;
                return { weapon, ammo };
            }
        }
        return {};
    }

    /**
     * Each ammo of the weapons the player carries, with the largest magazine of a weapon that takes it, read under the
     * inventory's lock: each stack's instance data, as the game built the weapon, else the base weapon's.
     */
    std::map<RE::TESAmmo*, int> carriedAmmo(const RE::PlayerCharacter& player, int& weapons)
    {
        std::map<RE::TESAmmo*, int> ammo;
        if (!player.inventoryList) {
            return ammo;
        }
        const RE::BSAutoReadLock lock{ player.inventoryList->rwLock };
        for (const auto& item : player.inventoryList->data) {
            const auto weapon = item.object ? item.object->As<RE::TESObjectWEAP>() : nullptr;
            if (!weapon) {
                continue;
            }
            ++weapons;
            for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get()) {
                const auto extra = stack->extra ? stack->extra->GetByType<RE::ExtraInstanceData>() : nullptr;
                const auto [kind, magazine] = weaponAmmo(*weapon, extra && extra->data ? extra->data.get() : nullptr);
                if (kind) {
                    auto& largest = ammo[kind];
                    largest = (std::max)(largest, magazine);
                }
            }
        }
        return ammo;
    }

    /**
     * Adds magazines of ammo for the weapon in hand, or for every weapon carried: each ammo once, in the largest
     * magazine of a weapon that takes it, as the game built the weapon. A weapon with no ammo takes none.
     */
    ActionResult addAmmo(const Params& params)
    {
        const auto& weapons = params.getString("weapons");
        const int magazines = params.getInt("magazines");
        if (auto refused = badCount(magazines, MAX_MAGAZINES)) {
            return *refused;
        }
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->loadedData) {
            return ActionResult::refused(common::text("items.notRead"));
        }
        if (weapons == AMMO_HELD) {
            int magazine = 0;
            const auto [weapon, ammo] = heldWeaponAmmo(*player, magazine);
            if (!weapon) {
                return ActionResult::refused(common::text("items.bulk.ammoNoWeapon"));
            }
            if (!ammo) {
                return ActionResult::refused(common::formatText("items.bulk.ammoNone", itemName(*weapon)));
            }
            const int rounds = (std::min)(roundsOf(*ammo, magazine, magazines), MAX_COUNT);
            const auto have = addToPlayer(*player, *ammo, static_cast<std::uint32_t>(rounds));
            const auto ammoName = itemName(*ammo);
            logger::info("Items: added {} x {} ({:08X}) for the held weapon", rounds, ammoName, ammo->GetFormID());
            auto result = ActionResult::done(common::formatText("items.bulk.ammoHeldDone", rounds, ammoName, have));
            result.data = { { "ammo", ammoName }, { "count", rounds }, { "have", static_cast<int>(have) } };
            return result;
        }
        if (weapons != AMMO_CARRIED) {
            return ActionResult::refused(common::formatText("items.bulk.ammoUnknown", weapons));
        }
        int carried = 0;
        const auto ammo = carriedAmmo(*player, carried);
        if (ammo.empty()) {
            return ActionResult::refused(common::text("items.bulk.ammoNoWeapons"));
        }
        for (const auto& [kind, magazine] : ammo) {
            addToPlayer(*player, *kind, static_cast<std::uint32_t>((std::min)(roundsOf(*kind, magazine, magazines), MAX_COUNT)));
        }
        logger::info("Items: added {} magazines of {} ammo for {} weapons", magazines, ammo.size(), carried);
        auto result = ActionResult::done(common::formatText("items.bulk.ammoCarriedDone",
            common::pluralText("items.bulk.ammoMagazines", magazines, magazines),
            common::pluralText("items.bulk.ammoKinds", ammo.size(), ammo.size()),
            common::pluralText("items.bulk.ammoWeapons", carried, carried)));
        result.data = { { "magazines", magazines }, { "ammo", static_cast<int>(ammo.size()) }, { "weapons", carried } };
        return result;
    }

    /**
     * Adds a kit of ItemKits.toml by its name, read again for the run: each of its items in its amount, a weapon with
     * its ammo, found in the index by its plugin and form ID. An item the load order does not have is skipped and
     * counted, as a kit may hold the DLC's and mods' items. An item with mods or a name is added a copy at a time, each
     * given its mods and its name (addKitCopies), a weapon's ammo once in the run however many lines name it (a scope
     * kit's line per optic), the mods and names skipped counted too.
     */
    ActionResult addKit(const Params& params)
    {
        const auto& name = params.getString("kit");
        const auto at = ready();
        if (!at) {
            return ActionResult::refused(common::text("items.notRead"));
        }
        const auto read = readKits(g_kitsFile);
        if (!read.error.empty()) {
            return ActionResult::failed(common::formatText("items.kit.badFile", read.error));
        }
        const auto kit = std::ranges::find(read.kits, name, &ItemKit::name);
        if (kit == read.kits.end()) {
            return ActionResult::refused(common::formatText("items.kit.unknown", name));
        }
        int added = 0;
        int missing = 0;
        int modsSkipped = 0;
        int namesSkipped = 0;
        const auto mods = modIndex(Await::Yes);
        // the items whose copies with mods have brought their ammo in this run
        std::set<std::uint32_t> withAmmo;
        for (const auto& item : kit->items) {
            const auto place = at.index->findForm(item.plugin, item.localId);
            const auto object = place ? formAt(*at.index, *place) : nullptr;
            if (!object) {
                logger::info("Items: kit '{}' has no item 0x{:X} of {} in the load order", name, item.localId, item.plugin);
                ++missing;
                continue;
            }
            if (!item.byCopy()) {
                addItem(*at.player, *object, static_cast<std::uint32_t>(item.count));
                ++added;
                continue;
            }
            std::vector<std::optional<std::size_t>> places;
            for (const auto& mod : item.mods) {
                places.push_back(mods ? mods->findForm(mod.plugin, mod.localId) : std::nullopt);
            }
            const auto copies = addKitCopies(*at.player, *object, item.count, places, item.name, withAmmo.insert(object->formID).second);
            added += copies.copies > 0 ? 1 : 0;
            modsSkipped += copies.modsSkipped;
            namesSkipped += copies.namesSkipped;
        }
        logger::info("Items: added kit '{}': {} items, {} missing, {} mods and {} names skipped", name, added, missing, modsSkipped, namesSkipped);
        auto message = common::pluralText("items.kit.done", added, name, added);
        if (missing > 0) {
            message += " " + common::pluralText("items.kit.missing", missing, missing);
        }
        if (modsSkipped > 0) {
            message += " " + common::pluralText("items.kit.modsSkipped", modsSkipped, modsSkipped);
        }
        if (namesSkipped > 0) {
            message += " " + common::pluralText("items.kit.namesSkipped", namesSkipped, namesSkipped);
        }
        auto result = ActionResult::done(message);
        result.data = { { "kit", name }, { "items", added }, { "missing", missing }, { "modsSkipped", modsSkipped }, { "namesSkipped", namesSkipped } };
        return result;
    }

    /**
     * Why a kit's Add cannot run now, as a favorite asks: ItemKits.toml no longer has a kit of the name, or cannot be read.
     */
    std::string checkKit(const Params& params)
    {
        const auto& name = params.getString("kit");
        const auto read = readKits(g_kitsFile);
        if (!read.error.empty()) {
            return common::formatText("favorites.check.kitsFile", read.error);
        }
        return std::ranges::contains(read.kits, name, &ItemKit::name) ? std::string() : common::formatText("favorites.check.kitGone", name);
    }
}

namespace cheats_tools::areas::items
{
    /**
     * Registers Items » Bulk adds' actions, persistent, as what they add is the save's. The kits are read from the
     * file given at each run of items.addKit.
     */
    void registerBulkActions(ActionRegistry& registry, const std::filesystem::path& kitsFile)
    {
        g_kitsFile = kitsFile;
        registry.add(
            { .id = ADD_COMPONENTS, .actionClass = ActionClass::Persistent, .params = { { .name = "count", .type = ParamType::Int, .defaultValue = 10 } }, .run = addComponents });
        registry.add({ .id = ADD_CAPS, .actionClass = ActionClass::Persistent, .params = { { .name = "count", .type = ParamType::Int, .defaultValue = 100 } }, .run = addCaps });
        registry.add({ .id = ADD_KEYS, .actionClass = ActionClass::Persistent, .run = addKeys });
        registry.add({ .id = ADD_MAGAZINES, .actionClass = ActionClass::Persistent, .run = addMagazines });
        registry.add({ .id = ADD_BOBBLEHEADS, .actionClass = ActionClass::Persistent, .run = addBobbleheads });
        registry.add({ .id = ADD_AMMO,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "weapons", .type = ParamType::String, .defaultValue = std::string(AMMO_HELD) },
                { .name = "magazines", .type = ParamType::Int, .defaultValue = 5 } },
            .run = addAmmo });
        registry.add({ .id = ADD_KIT,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "kit", .type = ParamType::String } },
            .run = addKit,
            .describe =
                [](const Params& params) {
                    return params.getString("kit");
                },
            .check = checkKit });
    }
}
