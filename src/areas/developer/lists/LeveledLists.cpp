#include "LeveledLists.h"

#include <algorithm>
#include <format>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "areas/items/Inventory.h"
#include "core/game/Forms.h"
#include "core/game/LoadOrder.h"
#include "core/perf/Perf.h"
#include "tool/QueryArgs.h"

using cheats_tools::lists::LeveledEntry;
using cheats_tools::lists::LeveledFacts;
using cheats_tools::lists::LeveledIndex;
using cheats_tools::lists::LeveledList;
using cheats_tools::lists::ListKind;

namespace
{
    using json = nlohmann::json;
    using enum RE::ENUM_FORM_ID;

    /**
     * What a form's type gives as a leveled list, none for a form that is none of the two kinds.
     */
    std::optional<ListKind> kindOf(const RE::TESForm& form)
    {
        return form.Is(kLVLI) ? std::optional(ListKind::Items) : form.Is(kLVLN) ? std::optional(ListKind::Npcs) : std::nullopt;
    }

    /**
     * The leveled list of a form, null for a form that is none of the two kinds.
     */
    RE::TESLeveledList* listOf(RE::TESForm& form)
    {
        if (const auto items = form.As<RE::TESLevItem>()) {
            return items;
        }
        return form.As<RE::TESLevCharacter>();
    }

    /**
     * A worker: reads the load order's leveled item and NPC lists (copied on the game thread), each by the editor ID the
     * game finds it by, or its form ID where the game has none.
     */
    LeveledIndex scanLists(const f4cf::game::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const auto ranks = f4cf::game::getPluginRanks();
        std::vector<std::string> plugins(ranks.size());
        for (const auto& [name, rank] : ranks) {
            plugins[rank] = name;
        }
        std::unordered_map<const RE::TESForm*, std::string> editorIds;
        for (auto& [editorId, form] : f4cf::game::readEditorIds([](const RE::ENUM_FORM_ID type) {
                 return type == kLVLI || type == kLVLN;
             })) {
            editorIds.emplace(form, std::move(editorId));
        }
        std::vector<LeveledList> lists;
        std::size_t unnamed = 0;
        for (const auto type : { kLVLI, kLVLN }) {
            for (const auto form : forms.of(type)) {
                const auto plugin = form ? f4cf::game::getPluginForm(*form) : std::nullopt;
                const auto rank = plugin ? ranks.find(plugin->plugin) : ranks.end();
                if (rank == ranks.end()) {
                    continue;
                }
                const auto editorId = editorIds.find(form);
                unnamed += editorId == editorIds.end() ? 1 : 0;
                lists.push_back({ .formId = form->GetFormID(),
                    .plugin = rank->second,
                    .localId = plugin->localId,
                    .editorId = editorId == editorIds.end() ? std::format("{:08X}", form->GetFormID()) : editorId->second,
                    .kind = type == kLVLI ? ListKind::Items : ListKind::Npcs });
            }
        }
        logger::info("Leveled lists: {} read, {} with no editor ID", lists.size(), unnamed);
        return { std::move(plugins), std::move(lists) };
    }

    // the load order's leveled lists, read on a worker from the first ask on
    f4cf::common::BackgroundRead<LeveledIndex> g_index([] {
        return [forms = f4cf::game::FormArrays::copy({ kLVLI, kLVLN })] {
            return scanLists(forms);
        };
    });
    bool g_dataLoaded = false;

    /**
     * What an entry gives, by the name the panel shows: a list by its editor ID, a thing by its name, else the form ID.
     */
    std::string entryName(const RE::TESForm& form, const LeveledIndex* index)
    {
        if (const auto place = index ? index->byForm(form.GetFormID()) : std::nullopt) {
            return index->lists()[*place].editorId;
        }
        auto name = cheats_tools::areas::items::itemName(form);
        return name.empty() ? std::format("{:08X}", form.GetFormID()) : name;
    }

    /**
     * A list as devbench reads it: its own values and its entries.
     */
    json factsJson(const LeveledFacts& facts)
    {
        auto entries = json::array();
        for (const auto& entry : facts.entries) {
            entries.push_back({ { "formId", std::format("{:08X}", entry.formId) },
                { "name", entry.name },
                { "level", entry.level },
                { "count", entry.count },
                { "chanceNone", entry.chanceNone },
                { "byScript", entry.byScript },
                { "list", entry.isList } });
        }
        return { { "formId", std::format("{:08X}", facts.formId) },
            { "editorId", facts.editorId },
            { "plugin", facts.plugin },
            { "localId", std::format("0x{:X}", facts.localId) },
            { "kind", cheats_tools::lists::LIST_KIND_IDS[static_cast<std::size_t>(facts.kind)] },
            { "chanceNone", facts.chanceNone },
            { "chanceGlobal", facts.chanceGlobal },
            { "allLevels", facts.allLevels },
            { "eachInCount", facts.eachInCount },
            { "useAll", facts.useAll },
            { "entries", std::move(entries) } };
    }
}

namespace cheats_tools::areas::developer::lists
{
    /**
     * The game's data is loaded, so the lists can be read from now.
     */
    void setGameDataLoaded()
    {
        g_dataLoaded = true;
    }

    /**
     * The leveled item and NPC lists of the load order, read on a worker from the first ask once the game's data is
     * loaded. Null before that, and while the worker reads them unless the ask waits. Game thread only.
     */
    const LeveledIndex* leveledIndex(const common::Await await)
    {
        return g_dataLoaded ? g_index.get(await) : nullptr;
    }

    /**
     * A leveled list as the game has it now: its entries from the lowest level, those a script added in this save marked,
     * and its chance of nothing, the global's value where one gives it. None for a form that is no list of items or NPCs.
     */
    std::optional<LeveledFacts> readFacts(const std::uint32_t formId)
    {
        const auto form = RE::TESForm::GetFormByID(formId);
        const auto kind = form ? kindOf(*form) : std::nullopt;
        if (!kind) {
            return std::nullopt;
        }
        const auto& list = *listOf(*form);
        const auto index = leveledIndex(common::Await::No);
        LeveledFacts facts{ .formId = formId, .editorId = entryName(*form, index), .kind = *kind };
        if (auto plugin = f4cf::game::getPluginForm(*form)) {
            facts.plugin = std::move(plugin->plugin);
            facts.localId = plugin->localId;
        }
        using Flag = RE::TESLeveledList::Flag;
        const auto has = [flags = static_cast<std::uint8_t>(list.llFlags)](const Flag flag) {
            return (flags & std::to_underlying(flag)) != 0;
        };
        facts.allLevels = has(Flag::kCalculateFromAllLevels);
        facts.eachInCount = has(Flag::kCalculateForEachItemInCount);
        facts.useAll = has(Flag::kUseAll);
        facts.chanceNone = list.chanceNone;
        if (list.chanceGlobal) {
            facts.chanceNone = static_cast<int>(list.chanceGlobal->value);
            const auto editorId = list.chanceGlobal->GetFormEditorID();
            facts.chanceGlobal = editorId && *editorId ? editorId : std::format("{:08X}", list.chanceGlobal->GetFormID());
        }

        std::unordered_set<const RE::LEVELED_OBJECT*> added;
        for (std::size_t i = 0; list.scriptAddedLists && i < list.scriptListCount; ++i) {
            added.insert(list.scriptAddedLists[i]);
        }
        for (std::size_t i = 0; list.leveledLists && i < list.baseListCount; ++i) {
            const auto& entry = list.leveledLists[i];
            facts.entries.push_back({ .formId = entry.form ? entry.form->GetFormID() : 0,
                .name = entry.form ? entryName(*entry.form, index) : std::string(),
                .level = entry.level,
                .count = entry.count,
                .chanceNone = entry.chanceNone,
                .byScript = added.contains(&entry),
                .isList = entry.form && kindOf(*entry.form) });
        }
        facts.entries = cheats_tools::lists::byLevel(std::move(facts.entries));
        return facts;
    }

    /**
     * devbench's `lists`: the lists a query, a plugin and a kind find, as the page lists them, or with `form` that list
     * with its entries, null where it is none.
     */
    json readLists(const json& args)
    {
        if (const auto form = tool::textArg(args, "form", ""); !form.empty()) {
            leveledIndex(common::Await::Yes);
            const auto facts = readFacts(static_cast<std::uint32_t>(std::stoul(form, nullptr, 16)));
            return { { "list", facts ? factsJson(*facts) : json() } };
        }
        const auto index = leveledIndex(common::Await::Yes);
        if (!index) {
            return { { "error", "the game's data is not loaded" } };
        }
        std::optional<std::size_t> plugin;
        if (const auto name = tool::textArg(args, "plugin", ""); !name.empty()) {
            const auto found = std::ranges::find(index->plugins(), name);
            if (found == index->plugins().end()) {
                return { { "error", "no plugin " + name } };
            }
            plugin = static_cast<std::size_t>(found - index->plugins().begin());
        }
        std::optional<ListKind> kind;
        if (const auto id = tool::textArg(args, "type", ""); !id.empty()) {
            const auto found = std::ranges::find(cheats_tools::lists::LIST_KIND_IDS, id);
            if (found == cheats_tools::lists::LIST_KIND_IDS.end()) {
                return { { "error", "type is items or npcs" } };
            }
            kind = static_cast<ListKind>(found - cheats_tools::lists::LIST_KIND_IDS.begin());
        }
        const auto places = index->find(plugin, kind, search::SearchQuery(tool::textArg(args, "query", "")));
        const auto limit = tool::limitArg(args, 500);
        auto lists = json::array();
        for (std::size_t i = 0; i < places.size() && i < limit; ++i) {
            const auto& list = index->lists()[places[i]];
            lists.push_back({ { "formId", std::format("{:08X}", list.formId) },
                { "editorId", list.editorId },
                { "plugin", index->plugins()[list.plugin] },
                { "localId", std::format("0x{:X}", list.localId) },
                { "kind", cheats_tools::lists::LIST_KIND_IDS[static_cast<std::size_t>(list.kind)] } });
        }
        return { { "total", places.size() },
            { "items", index->count(plugin, ListKind::Items) },
            { "npcs", index->count(plugin, ListKind::Npcs) },
            { "plugins", index->sources().size() },
            { "lists", std::move(lists) } };
    }
}
