#include "ItemsModule.h"

#include <format>

#include "BulkActions.h"
#include "Config.h"
#include "ItemActions.h"
#include "ItemKits.h"
#include "ItemQueries.h"
#include "ItemScan.h"
#include "KitsView.h"
#include "ModActions.h"
#include "ModQueries.h"
#include "PowerArmorActions.h"
#include "PowerArmorQueries.h"
#include "PowerArmorView.h"
#include "RemoveAll.h"
#include "StatEdits.h"
#include "StatsReader.h"
#include "core/game/Forms.h"
#include "tool/DevBenchTool.h"

namespace
{
    /**
     * An item's stats as the items query answers them: what the help line says of it, and its damage types raw.
     */
    nlohmann::json statsJson(const RE::TESForm& form)
    {
        const auto stats = cheats_tools::areas::items::readItemStats(form);
        auto typed = [](const std::vector<cheats_tools::items::TypedAmount>& amounts) {
            auto list = nlohmann::json::array();
            for (const auto& [type, amount] : amounts) {
                list.push_back({ { "type", type }, { "amount", amount } });
            }
            return list;
        };
        auto raw = nlohmann::json::array();
        for (const auto& fact : cheats_tools::areas::items::damageTypeFacts(form)) {
            raw.push_back({ { "formId", std::format("{:08X}", fact.formId) }, { "resistance", fact.resistance }, { "id", fact.id }, { "amount", fact.amount } });
        }
        return { { "damage", stats.damage ? nlohmann::json(*stats.damage) : nlohmann::json(nullptr) },
            { "damages", typed(stats.damages) },
            { "ammo", stats.ammo },
            { "armorRating", stats.armorRating ? nlohmann::json(*stats.armorRating) : nlohmann::json(nullptr) },
            { "resistances", typed(stats.resistances) },
            { "weight", stats.weight },
            { "value", stats.value },
            { "mods", stats.mods },
            { "damageTypes", std::move(raw) } };
    }
}

namespace cheats_tools::areas::items
{
    /**
     * Registers the area's actions, and makes the Browser's and Bulk adds' views over the game. A Browser's Add tells its
     * result in the help line; a bulk add's row runs through the panel, so Remove every item asks first.
     */
    ItemsModule::ItemsModule(const ModuleContext& context)
        : AreaModule(context)
    {
        registerItemActions(context.registry);
        registerBulkActions(context.registry, modFolder() / KITS_FILE);
        registerRemoveAction(context.registry);
        registerModActions(context.registry);
        registerStatActions(context.registry, context.tracker.holds());
        registerPowerArmorActions(context.registry);
        _browserView = std::make_shared<ItemBrowserView>(ItemBrowserHost{ .index =
                                                                              [] {
                                                                                  return itemIndex(common::Await::No);
                                                                              },
            .inventoryCount =
                [](const std::uint32_t formId) {
                    return inventoryCount(formId);
                },
            .stats = [](const std::uint32_t formId) -> std::optional<cheats_tools::items::ItemStats> {
                const auto form = RE::TESForm::GetFormByID(formId);
                return form ? std::optional(readItemStats(*form)) : std::nullopt;
            },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                },
            // a session override of the config's [Items] key, never written to the file, which Mods Config shows as one:
            // set only while it differs from the file's value, so it is cleared first, which loads the file's value
            .setOption =
                [](const BrowserOption option, const bool on) {
                    const auto [key, saved] = [option]() -> std::pair<const char*, const bool*> {
                        switch (option) {
                        case BrowserOption::ObtainableOnly:
                            return { "bObtainableOnly", &g_config.obtainableOnly };
                        case BrowserOption::CollapseSameNames:
                            return { "bCollapseSameNames", &g_config.collapseSameNames };
                        case BrowserOption::PluginsByName:
                            return { "bPluginsByName", &g_config.pluginsByName };
                        }
                        return { "bCollapseSameNames", &g_config.collapseSameNames };
                    }();
                    const auto owner = std::string(Version::PROJECT);
                    g_config.clearConfigOverride(owner, "Items", key);
                    if (*saved == on) {
                        return;
                    }
                    if (const auto set = g_config.setConfigOverride(owner, "Items", key, on); !set) {
                        logger::warn("Items: the browser's option {} was not set: {}", key, set.error());
                    }
                } });
        _modsView = std::make_shared<ModsView>(ModsHost{ .index =
                                                             [] {
                                                                 return modIndex(common::Await::No);
                                                             },
            .stacks =
                [] {
                    return modStacks();
                },
            .formRef = [](const std::uint32_t formId) -> std::optional<actions::FormRef> {
                const auto form = RE::TESForm::GetFormByID(formId);
                const auto plugin = form ? f4cf::game::getPluginForm(*form) : std::nullopt;
                return plugin ? std::optional(actions::FormRef{ .plugin = plugin->plugin, .localId = plugin->localId }) : std::nullopt;
            },
            .itemName =
                [](const std::string& name) {
                    return g_config.hideSortingTags ? std::string(cheats_tools::items::withoutTag(name)) : name;
                },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                } });
        _statsView = std::make_shared<ItemStatsView>(ItemStatsHost{ .stacks = modStacks,
            .itemName =
                [](const std::string& name) {
                    return g_config.hideSortingTags ? std::string(cheats_tools::items::withoutTag(name)) : name;
                },
            .sheet = itemSheet,
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runValue(actionId, params, std::move(onResult));
                } });
        _powerArmorView = std::make_shared<PowerArmorView>(PowerArmorHost{ .sets =
                                                                               [] {
                                                                                   return powerArmorSets(common::Await::No);
                                                                               },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                } });
        _kitsView = std::make_shared<KitsView>(KitsHost{ .kits =
                                                             [] {
                                                                 return readKits(modFolder() / KITS_FILE);
                                                             },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                } });
        _bulkAddsView = std::make_shared<BulkAddsView>(BulkAddsHost{ .run = [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
            _context.panel.runRow(actionId, params, std::move(onResult));
        } });
    }

    /**
     * Items: Browser, Mods, Stats, Power armor, Kits, then Bulk adds.
     */
    ui::Area ItemsModule::panelArea() const
    {
        return { .id = "items",
            .pages = { { .id = "browser", .view = _browserView },
                { .id = "mods", .view = _modsView },
                { .id = "stats", .view = _statsView, .viewActions = { SET_STAT } },
                { .id = "powerArmor", .view = _powerArmorView },
                { .id = "kits", .view = _kitsView },
                { .id = "bulk", .view = _bulkAddsView } } };
    }

    /**
     * The items queries: the load order's items as the browser lists them, and the player's inventory with what Remove every item keeps.
     */
    void ItemsModule::addQueries(tool::DevBenchTool& tool)
    {
        const ItemQueriesHost host{ .index =
                                        [] {
                                            return itemIndex(common::Await::Yes);
                                        },
            .inventoryCount =
                [](const std::uint32_t formId) {
                    return inventoryCount(formId);
                },
            .keywords =
                [](const std::uint32_t formId) {
                    const auto form = RE::TESForm::GetFormByID(formId);
                    return form ? f4cf::game::getKeywordEditorIds(*form) : std::vector<std::string>();
                },
            .armor =
                [](const std::uint32_t formId) {
                    const auto form = RE::TESForm::GetFormByID(formId);
                    return form ? ArmorFacts{ .slots = bipedSlots(*form), .race = armorRace(*form) } : ArmorFacts();
                },
            .stats =
                [](const std::uint32_t formId) {
                    const auto form = RE::TESForm::GetFormByID(formId);
                    return form ? statsJson(*form) : nlohmann::json();
                },
            .inventory =
                [] {
                    return playerStacks();
                } };
        tool.addQuery({ .name = "items",
            .summary = "items finds the load order's items, to add one with run items.add",
            .description = "the load order's items, as the item browser lists them (read on the first call): those of a source and a type that a "
                           "query finds, in name order. Answers total (how many match) and items, each its name, plugin and localId (the form "
                           "items.add takes), type, groups, and have (how many the player has); with stats, each its stats as the browser's help line has them",
            .arguments = { { "query",
                               { { "type", "string" },
                                   { "description",
                                       "items: words that each start a word of the name, or a form ID (four to eight hex digits, in this load order or within its plugin); none "
                                       "lists every item" } } },
                { "source", { { "type", "string" }, { "description", "items: all (the default), or a plugin's file name" } } },
                { "type",
                    { { "type", "string" },
                        { "description", "items: all (the default), a type (weapons, armor, ammo, aid, books, misc, keys) or a group (weapons.energy, aid.chems, ...)" } } },
                { "limit", { { "type", "integer" }, { "description", "items: the most to list, 50 by default, up to 500" } } },
                { "keywords", { { "type", "boolean" }, { "description", "items: true adds each item's keywords' editor IDs" } } },
                { "slots", { { "type", "boolean" }, { "description", "items: true adds each armor's biped slots (30 to 61) and race (its name and form ID)" } } },
                { "stats",
                    { { "type", "boolean" },
                        { "description",
                            "items: true adds each item's stats as the browser's help line has them, from its record: damage, damages, ammo, armorRating, "
                            "resistances, weight, value and mods (its default template's), and damageTypes (each its formId, resistance, id: its kind, and amount); damages and "
                            "resistances are by kind (energy, cryo...), a physical one's in damage or armorRating" } } } },
            .handler = [host](const nlohmann::json& args) {
                return itemsQuery(host, args);
            } });
        tool.addQuery({ .name = "inventory",
            .summary = "inventory lists the player's stacks and what Remove every item keeps",
            .description = "every stack of the player's inventory, in its order: name, plugin and localId (the form items.add takes), type (the record's), "
                           "count, worn, and keep: why Remove every item (items.removeAll) keeps it (pipBoy, quest, notPlayable, holotape, powerArmor), null where it "
                           "removes it; with the stacks and items it would remove and keep",
            .handler = [host](const nlohmann::json&) {
                return inventoryQuery(host);
            } });
        const ModQueriesHost modsHost{ .index =
                                           [] {
                                               return modIndex(common::Await::Yes);
                                           },
            .stacks =
                [] {
                    return modStacks();
                },
            .keywordId =
                [](const std::uint32_t formId) {
                    const auto keyword = RE::TESForm::GetFormByID<RE::BGSKeyword>(formId);
                    return keyword ? std::string(keyword->formEditorID.c_str()) : std::format("{:08X}", formId);
                } };
        tool.addQuery({ .name = "mods",
            .summary = "mods lists the mods that fit the held weapon or an item carried, to attach one with run items.attachMod",
            .description = "the load order's object mods that fit an item the player carries, by the workbench's rule without its recipe (read on the "
                           "first call): by slot, Legendary first, each slot its name, attach point and attached mod, each mod its name, plugin and "
                           "localId (the mod items.attachMod takes), form, attachPoint, opens, targetKeywords, looseItem, legendary, inert (no property: a legendary one is listed "
                           "only attached), attached and fits. "
                           "items: true lists the player's weapon and armor stacks instead (name, form, plugin, localId, stack, kind, held, worn, "
                           "powerArmor, legendary, mods)",
            .arguments = { { "form", { { "type", "string" }, { "description", "mods: the item's form ID in hex; the held weapon by default" } } },
                { "stack",
                    { { "type", "integer" }, { "description", "mods: the item's stack, its place in the item's chain of stacks; the equipped one by default, else the first" } } },
                { "query", { { "type", "string" }, { "description", "mods: words that each start a word of a mod's name" } } },
                { "raw", { { "type", "boolean" }, { "description", "mods: true adds the item's record slots and keywords, its open slots and its instance's mods" } } },
                { "items", { { "type", "boolean" }, { "description", "mods: true lists the player's weapon and armor stacks instead" } } } },
            .handler = [modsHost](const nlohmann::json& args) {
                return modsQuery(modsHost, args);
            } });
        tool.addQuery({ .name = "itemStats",
            .summary = "itemStats reads the stats of the held weapon or an item carried, one changed with run items.setStat and put back with run items.resetStat",
            .description = "the stats of an item the player carries, as Items » Stats shows them: item, its name, form, ownData (data of its own, not its record's), inHand, "
                           "ammo, projectile, mods, shotsPerSecond and stats, each its id (the stat items.setStat takes), name, value, start (the one from before while it is "
                           "changed) and readOnly; null for none; edited, every item with a stat changed, each stat from and to; applied (the changes are in the game: not "
                           "while a save is written); and what the game makes of the items: armorRating and carried, the weight",
            .arguments = { { "form", { { "type", "string" }, { "description", "itemStats: the item's form ID in hex; the held weapon by default" } } },
                { "stack", { { "type", "integer" }, { "description", "itemStats: the item's stack; the equipped one by default, else the first" } } } },
            .handler = statsQuery });
        tool.addQuery({ .name = "powerArmor",
            .summary = "powerArmor lists the power armor sets, to place one with run items.placePowerArmor",
            .description = "the load order's power armor by family (read on the first call): sets (how many), families, each its id (the set "
                           "items.placePowerArmor takes), name, set (it has a piece in every slot), missing slots and slots, each slot's pieces (formId, "
                           "plugin, localId, name), the set's first; loose, the pieces of no family or slot; and frames, the furniture records that are "
                           "power armor frames (FurnitureTypePowerArmor) with their keywords. ref: a reference's inventory stacks instead, each its count, "
                           "flags, equipped and health (a fusion core's charge, a piece's condition; null for full)",
            .arguments = { { "ref", { { "type", "string" }, { "description", "powerArmor: a reference's form ID in hex, or player" } } } },
            .handler = [](const nlohmann::json& args) {
                return powerArmorQuery(args);
            } });
    }

    /**
     * The items may be read from now on.
     */
    void ItemsModule::onGameDataLoaded()
    {
        setGameDataLoaded();
    }

    /**
     * Starts reading the items and the mods on a worker, so the search finds them.
     */
    void ItemsModule::onSearchStarted()
    {
        itemIndex(common::Await::No);
        modIndex(common::Await::No);
    }

    /**
     * Mods and Stats forget the item picked: the inventory is the save's.
     */
    void ItemsModule::onSessionLoaded()
    {
        _modsView->forget();
        _statsView->forget();
    }
}
