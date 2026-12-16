#include "PerkActions.h"

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/common/Texts.h"
#include "core/perf/Perf.h"
#include "items/GameText.h"
#include "tool/QueryArgs.h"

using cheats_tools::player::Perk;
using cheats_tools::player::PerkChart;
using cheats_tools::player::PerkRecord;
using cheats_tools::player::SECTION_IDS;
using cheats_tools::player::SPECIAL_COUNT;
using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;

    // a light plugin's forms start with FE, then its 12-bit index; runtime forms start with FF and have no plugin
    constexpr std::uint32_t LIGHT_PREFIX = 0xFE000000;
    constexpr std::uint32_t RUNTIME_PREFIX = 0xFF000000;

    // devbench's perks: how many it lists by default, and at most
    // the most perks one perks call lists
    constexpr std::size_t MAX_LIMIT = 500;

    bool g_gameDataLoaded = false;
    // each rank's text as the game gives it, by its form, read on the first ask
    std::unordered_map<std::uint32_t, std::string> g_rankTexts;

    /**
     * What the perk read gives: the chart, and the records it was built from with each one's conditions as read, for
     * devbench's perks with records.
     */
    struct PerksRead
    {
        PerkChart chart;
        std::vector<PerkRecord> records;
        std::unordered_map<std::uint32_t, json> conditions;
    };

    RE::PlayerCharacter* loadedPlayer()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? player : nullptr;
    }

    /**
     * A script function's index as a condition keeps it: its code less the console's 0x1000 (GetBaseValue is 0x115, seen
     * in the game on Iron Fist's ranks).
     */
    constexpr std::uint16_t conditionIndex(const RE::SCRIPT_OUTPUT function)
    {
        return static_cast<std::uint16_t>(std::to_underlying(function) & 0x0FFF);
    }

    /**
     * The SPECIAL a perk's conditions require and the value: the first condition that compares one of the seven SPECIAL
     * actor values (GetValue, GetBaseValue or GetPermanentValue) as at least a number. A perk of the game's chart
     * requires its SPECIAL this way (Iron Fist: GetBaseValue Strength >= 1); one with no such condition, as a
     * companion's, is under Other.
     */
    std::optional<std::pair<std::size_t, int>> requiredSpecial(const RE::BGSPerk& perk, const std::array<const RE::ActorValueInfo*, SPECIAL_COUNT>& specials)
    {
        for (auto item = perk.perkConditions.head; item; item = item->next) {
            const auto& data = item->data;
            const auto function = conditionIndex(data.functionData.function.get());
            if ((function != conditionIndex(RE::SCRIPT_OUTPUT::FUNCTION_GET_ACTOR_VALUE) && function != conditionIndex(RE::SCRIPT_OUTPUT::FUNCTION_GET_BASE_ACTOR_VALUE) &&
                    function != conditionIndex(RE::SCRIPT_OUTPUT::FUNCTION_GET_PERMANENT_ACTOR_VALUE)) ||
                data.valueIsGlobal || data.condition != RE::ENUM_COMPARISON_CONDITION::kGreaterThanEqual) {
                continue;
            }
            const auto av = static_cast<const RE::ActorValueInfo*>(data.functionData.param[0]);
            for (std::size_t stat = 0; stat < specials.size(); ++stat) {
                if (av && av == specials[stat]) {
                    return std::pair{ stat, static_cast<int>(data.value) };
                }
            }
        }
        return std::nullopt;
    }

    /**
     * A perk's conditions as the game keeps them, for devbench: each one's function code, its first parameter and which
     * SPECIAL that is where it is one, the comparison, and the value or that it is a global.
     */
    json conditionsJson(const RE::BGSPerk& perk, const std::array<const RE::ActorValueInfo*, SPECIAL_COUNT>& specials)
    {
        auto list = json::array();
        for (auto item = perk.perkConditions.head; item; item = item->next) {
            const auto& data = item->data;
            const auto param = data.functionData.param[0];
            json special;
            for (std::size_t stat = 0; stat < specials.size(); ++stat) {
                if (param && param == specials[stat]) {
                    special = SECTION_IDS[stat];
                }
            }
            list.push_back({ { "function", std::format("0x{:X}", std::to_underlying(data.functionData.function.get())) },
                { "param", std::format("0x{:X}", reinterpret_cast<std::uintptr_t>(param)) },
                { "special", special },
                { "condition", static_cast<int>(data.condition) },
                { "global", static_cast<bool>(data.valueIsGlobal) },
                { "value", data.valueIsGlobal ? 0.0f : data.value } });
        }
        return list;
    }

    /**
     * A worker: reads every perk record of the load order (copied on the game thread), as the game's data has them,
     * and builds the chart (`PerkChart`). A perk's plugin is the file that defines it, ranked by the data handler's file
     * list as the item scan ranks its plugins; its local form ID is its form ID less the plugin's index.
     */
    PerksRead scanPerks(const cheats_tools::areas::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            logger::warn("Perks: no data handler, no perks read");
            return {};
        }
        std::unordered_map<std::string, std::size_t> rankByName;
        for (const auto file : dataHandler->files) {
            if (file && file != dataHandler->activeFile && file->filename[0] != '\0') {
                rankByName.try_emplace(file->filename, rankByName.size());
            }
        }
        if (const auto active = dataHandler->activeFile; active && active->filename[0] != '\0') {
            rankByName.insert_or_assign(active->filename, rankByName.size());
        }

        const auto& values = *RE::ActorValue::GetSingleton();
        const std::array<const RE::ActorValueInfo*, SPECIAL_COUNT>
            specials{ values.strength, values.perception, values.endurance, values.charisma, values.intelligence, values.agility, values.luck };

        PerksRead read;
        auto& records = read.records;
        for (const auto perk : forms.of<RE::BGSPerk>()) {
            if (!perk || (perk->formID & 0xFF000000) == RUNTIME_PREFIX) {
                continue;
            }
            const auto owner = perk->GetFile(0);
            if (!owner || owner->filename[0] == '\0') {
                continue;
            }
            const bool light = (perk->formID & 0xFF000000) == LIGHT_PREFIX;
            const auto rank = rankByName.find(owner->filename);
            PerkRecord record{ .formId = perk->formID,
                .plugin = cheats_tools::items::gameTextToUtf8(owner->filename),
                .localId = perk->formID & (light ? 0x00000FFFu : 0x00FFFFFFu),
                .pluginRank = rank == rankByName.end() ? rankByName.size() : rank->second,
                .name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*perk, false)),
                .playable = perk->data.playable,
                .hidden = perk->data.hidden,
                .level = perk->data.level,
                .next = perk->nextPerk ? std::optional(perk->nextPerk->formID) : std::nullopt };
            if (const auto special = requiredSpecial(*perk, specials)) {
                record.special = special->first;
                record.specialValue = special->second;
            }
            read.conditions[perk->formID] = conditionsJson(*perk, specials);
            records.push_back(std::move(record));
        }
        read.chart = PerkChart(records);
        logger::info("Perks: {} perks in the chart from {} records", read.chart.perks().size(), records.size());
        return read;
    }

    // the load order's perks, read on a worker from the first ask on
    cheats_tools::areas::LoadOrderIndex<PerksRead> g_perks([] {
        return [forms = cheats_tools::areas::FormArrays::copy({ RE::ENUM_FORM_ID::kPERK })] {
            return scanPerks(forms);
        };
    });

    /**
     * The perk read, null before the game's data is loaded and, unless the ask waits, while the worker reads it.
     */
    PerksRead* perksRead(const cheats_tools::areas::Await await)
    {
        return g_gameDataLoaded ? g_perks.get(await) : nullptr;
    }

    /**
     * Whether the player has each rank of a perk: a rank's record is in the player's perks at any rank.
     */
    std::vector<bool> heldRanks(RE::PlayerCharacter& player, const Perk& perk)
    {
        std::vector<bool> held;
        for (const auto formId : perk.ranks) {
            const auto rank = RE::TESForm::GetFormByID<RE::BGSPerk>(formId);
            held.push_back(rank && player.GetPerkRank(rank) > 0);
        }
        return held;
    }

    std::string localIdText(const std::uint32_t localId)
    {
        return std::format("0x{:X}", localId);
    }

    /**
     * The perk records the chart was built from, every one whose name the query finds, at most `limit`: what the scan
     * read of each (form, flags, level, next rank, the SPECIAL its conditions require), to check a perk the chart
     * leaves out.
     */
    json recordsJson(const PerksRead& read, const cheats_tools::search::SearchQuery& query, const std::size_t limit)
    {
        auto list = json::array();
        std::size_t total = 0;
        for (const auto& record : read.records) {
            if (!query.empty() && !cheats_tools::search::matches(query, cheats_tools::search::FoldedName(record.name))) {
                continue;
            }
            ++total;
            if (list.size() >= limit) {
                continue;
            }
            list.push_back({ { "name", record.name },
                { "formId", std::format("0x{:08X}", record.formId) },
                { "plugin", record.plugin },
                { "playable", record.playable },
                { "hidden", record.hidden },
                { "level", record.level },
                { "next", record.next ? json(std::format("0x{:08X}", *record.next)) : json() },
                { "special", record.special ? json(SECTION_IDS[*record.special]) : json() },
                { "needs", record.specialValue },
                { "conditions", read.conditions.contains(record.formId) ? read.conditions.at(record.formId) : json::array() } });
        }
        return { { "loaded", true }, { "total", total }, { "records", std::move(list) } };
    }

    /**
     * A perk at the rank a run sets, as its row's slider reads, "Toughness 3 / 5"; empty where the chart lacks the perk.
     */
    std::string describePerkRank(const Params& params)
    {
        const auto& form = params.getForm("perk");
        const auto chart = cheats_tools::areas::player::perkChart(cheats_tools::areas::Await::No);
        const auto perk = chart ? chart->findPerk(form.plugin, form.localId) : nullptr;
        return perk ? common::formatText("favorites.describe.perkRank", perk->name, params.getInt("rank"), perk->ranks.size()) : std::string();
    }

    /**
     * Sets a perk's rank, from 0 to its ranks: the ranks above it removed, the highest first, then the ranks up to it
     * added, at no perk points (Actor::RemovePerk, Actor::AddPerk). Refused for a perk the chart does not have. A
     * removal takes effect on a later frame (seen in the game: GetPerkRank still has the rank right after), so the
     * result tells the rank set, not one read back.
     */
    ActionResult setPerkRank(const Params& params)
    {
        const auto player = loadedPlayer();
        if (!player) {
            return ActionResult::refused(common::text("player.noGame"));
        }
        const auto& form = params.getForm("perk");
        const auto chart = cheats_tools::areas::player::perkChart(cheats_tools::areas::Await::Yes);
        const auto perk = chart ? chart->findPerk(form.plugin, form.localId) : nullptr;
        if (!perk) {
            return ActionResult::refused(common::formatText("player.perk.notFound", localIdText(form.localId), form.plugin));
        }
        const int rank = params.getInt("rank");
        const int ranks = static_cast<int>(perk->ranks.size());
        if (rank < 0 || rank > ranks) {
            return ActionResult::refused(common::formatText("player.perk.range", perk->name, ranks));
        }
        const auto change = PerkChart::changeTo(*perk, heldRanks(*player, *perk), rank);
        for (const auto formId : change.remove) {
            if (const auto record = RE::TESForm::GetFormByID<RE::BGSPerk>(formId)) {
                player->RemovePerk(record);
            }
        }
        for (const auto formId : change.add) {
            if (const auto record = RE::TESForm::GetFormByID<RE::BGSPerk>(formId)) {
                player->AddPerk(record, 0);
            }
        }
        logger::info("Perks: {} set to rank {} ({} added, {} removed)", perk->name, rank, change.add.size(), change.remove.size());
        auto result = ActionResult::done(common::formatText("player.perk.done", perk->name, rank, ranks));
        result.data = { { "rank", rank } };
        return result;
    }
}

namespace cheats_tools::areas::player
{
    /**
     * Registers the perk chart's action: a perk's rank, persistent, as the save keeps a perk.
     */
    void registerPerkActions(ActionRegistry& registry)
    {
        registry.add({ .id = PERK_RANK,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "perk", .type = ParamType::Form }, { .name = "rank", .type = ParamType::Int } },
            .run = setPerkRank,
            .rerun = false,
            .describe = describePerkRank });
    }

    /**
     * The game's data is loaded, so the perk records can be read from now.
     */
    void setGameDataLoaded()
    {
        g_gameDataLoaded = true;
    }

    /**
     * The perk chart of the load order, read on a worker from the first ask once the game's data is loaded, and kept
     * until the game quits, as the load order does not change. Null before the data is loaded, and while the worker
     * reads it unless the ask waits. Game thread only.
     */
    const PerkChart* perkChart(const Await await)
    {
        const auto read = perksRead(await);
        return read ? &read->chart : nullptr;
    }

    /**
     * The player's rank of a perk, the last of its ranks the player has; none while no player is loaded.
     */
    std::optional<int> perkRank(const Perk& perk)
    {
        const auto player = loadedPlayer();
        return player ? std::optional(PerkChart::rankOf(perk, heldRanks(*player, perk))) : std::nullopt;
    }

    /**
     * A perk rank's text as the game shows it in the perk chart (TESDescription::GetDescription, which fills in the
     * values the text names), on one line, read on the first ask and kept; empty for a form that is not a perk.
     */
    std::string perkRankText(const std::uint32_t formId)
    {
        if (const auto found = g_rankTexts.find(formId); found != g_rankTexts.end()) {
            return found->second;
        }
        std::string text;
        if (const auto perk = RE::TESForm::GetFormByID<RE::BGSPerk>(formId)) {
            RE::BSStringT<char> description;
            static_cast<RE::TESDescription&>(*perk).GetDescription(description, perk);
            if (description.c_str()) {
                text = cheats_tools::items::gameTextToUtf8(std::string_view(description));
            }
        }
        std::ranges::replace_if(
            text,
            [](const char c) {
                return c == '\r' || c == '\n';
            },
            ' ');
        while (!text.empty() && text.back() == ' ') {
            text.pop_back();
        }
        return g_rankTexts.emplace(formId, std::move(text)).first->second;
    }

    /**
     * The chart's perks for devbench's `perks`: those of a section (`special`, a SPECIAL or other) whose names match
     * `query`, in the chart's order, at most `limit`. Each with its name, plugin and local form ID (the form
     * player.perkRank takes), section, the SPECIAL value it needs, each rank's level, the player's rank, and the text of
     * the next rank (the last at the top).
     */
    json readPerks(const json& args)
    {
        const auto player = loadedPlayer();
        if (!player) {
            return { { "loaded", false } };
        }
        std::optional<std::size_t> section;
        if (const auto name = tool::textArg(args, "special", ""); !name.empty()) {
            const auto found = std::ranges::find(SECTION_IDS, name);
            if (found == SECTION_IDS.end()) {
                throw std::invalid_argument(std::format("special is a SPECIAL stat or other, not {}", name));
            }
            section = static_cast<std::size_t>(found - SECTION_IDS.begin());
        }
        const auto query = search::SearchQuery(tool::textArg(args, "query", ""));
        const auto limit = tool::limitArg(args, MAX_LIMIT);

        const auto read = perksRead(Await::Yes);
        if (!read) {
            return { { "loaded", false } };
        }
        const auto& chart = read->chart;
        if (tool::flagArg(args, "records")) {
            return recordsJson(*read, query, limit);
        }
        const auto places = chart.find(section, query);
        auto list = json::array();
        for (const auto place : places) {
            if (list.size() >= limit) {
                break;
            }
            const auto& perk = chart.perks()[place];
            const int rank = PerkChart::rankOf(perk, heldRanks(*player, perk));
            const auto about = static_cast<std::size_t>((std::min)(rank + 1, static_cast<int>(perk.ranks.size())));
            list.push_back({ { "name", perk.name },
                { "plugin", perk.plugin },
                { "localId", localIdText(perk.localId) },
                { "special", SECTION_IDS[perk.section] },
                { "needs", perk.specialValue },
                { "levels", perk.levels },
                { "ranks", perk.ranks.size() },
                { "rank", rank },
                { "text", about > 0 ? perkRankText(perk.ranks[about - 1]) : std::string() } });
        }
        return { { "loaded", true }, { "total", places.size() }, { "chart", chart.perks().size() }, { "perks", std::move(list) } };
    }
}
