#include "FactionActions.h"

#include <format>
#include <map>
#include <utility>

#include "PickedActor.h"
#include "areas/GameForms.h"
#include "areas/LoadOrderScan.h"
#include "core/common/Texts.h"
#include "core/game/Factions.h"
#include "core/game/PlayerNodes.h"
#include "tool/QueryArgs.h"

using cheats_tools::player::Relation;
using cheats_tools::records::ListedRecord;
using cheats_tools::records::RecordIndex;
using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::nameOrId;
    using cheats_tools::areas::target::Needs;
    using cheats_tools::areas::target::pickedActor;
    using cheats_tools::areas::target::pickedName;
    using cheats_tools::areas::target::whyNotActor;
    using enum RE::ENUM_FORM_ID;

    constexpr auto FACTION_PARAM = "faction";
    // the game's rank of who is not in a faction, and of a new member
    constexpr std::int8_t NOT_MEMBER = -1;
    constexpr std::int8_t NEW_MEMBER = 0;

    // the rank an actor had in a faction as the session took it out, by the actor's form ID and the faction's
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::int8_t> g_ranks;

    cheats_tools::areas::LoadOrderIndex<RecordIndex> g_index(cheats_tools::areas::InSearch::Yes, cheats_tools::areas::recordsByEditorId("Factions", RE::ENUM_FORM_ID::kFACT));

    RE::TESFaction* factionOf(const ListedRecord& listed)
    {
        return RE::TESForm::GetFormByID<RE::TESFaction>(listed.formId);
    }

    /**
     * Puts the picked actor in a faction, at the rank it had there where the session took it out, or takes it out of one.
     * The loaded actors' cached reactions are dropped, or they go on as before. A Unique actor's is in its record, as the
     * game keeps it.
     */
    ActionResult setMember(const Params& params)
    {
        if (const auto why = whyNotActor(Needs::Actor); !why.empty()) {
            return ActionResult::refused(why);
        }
        const auto& ref = params.getForm(FACTION_PARAM);
        const auto form = cheats_tools::areas::formOf(ref);
        const auto faction = form ? form->As<RE::TESFaction>() : nullptr;
        if (!faction) {
            return ActionResult::refused(common::formatText("reputation.notFound", std::format("{:06X}", ref.localId), ref.plugin));
        }
        const bool join = params.getInt(VALUE_PARAM) != 0;
        const auto actor = pickedActor();
        const auto name = pickedName();
        const auto before = actor->GetFactionRank(faction, false);
        const std::pair key{ actor->GetFormID(), faction->GetFormID() };
        if (!join && before > NOT_MEMBER) {
            g_ranks[key] = static_cast<std::int8_t>(before);
        }
        const auto kept = g_ranks.find(key);
        actor->SetFactionRank(faction, !join ? NOT_MEMBER : kept == g_ranks.end() ? NEW_MEMBER : kept->second);
        if (const auto lists = RE::ProcessLists::GetSingleton()) {
            lists->ClearCachedFactionFightReactions();
        }
        const auto rank = actor->GetFactionRank(faction, false);
        logger::info("Target: {} ({:08X}) in faction {} from rank {} to {}", name, actor->GetFormID(), nameOrId(*faction), before, rank);
        if ((rank > NOT_MEMBER) != join) {
            return ActionResult::failed(common::formatText("factions.member.failed", name));
        }
        auto result = ActionResult::done(common::formatText(join ? "factions.member.on" : "factions.member.off", name, nameOrId(*faction)));
        result.data = { { "rank", static_cast<int>(rank) } };
        return result;
    }

    std::optional<int> rankOf(const ListedRecord& listed)
    {
        const auto actor = pickedActor();
        const auto faction = actor ? factionOf(listed) : nullptr;
        return faction ? std::optional(static_cast<int>(actor->GetFactionRank(faction, false))) : std::nullopt;
    }

    std::optional<Relation> relationOf(const ListedRecord& listed)
    {
        const auto faction = f4cf::game::isPlayerLoaded() ? factionOf(listed) : nullptr;
        return faction ? std::optional(cheats_tools::player::relationOf(static_cast<int>(f4cf::game::getReactionToPlayer(*faction)), false)) : std::nullopt;
    }
}

namespace cheats_tools::areas::target
{
    /**
     * The load order's factions, read on a worker from the first ask once the game's data is loaded. Null before that, and
     * while the worker reads them unless the ask waits.
     */
    const RecordIndex* factionIndex(const common::Await await)
    {
        return g_index.get(await);
    }

    void registerFactionActions(ActionRegistry& registry)
    {
        registry.add({ .id = SET_MEMBER,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = FACTION_PARAM, .type = ParamType::Form }, { .name = VALUE_PARAM, .type = ParamType::Int } },
            .run = setMember,
            .favorite = false,
            .recent = false });
    }

    /**
     * On a new game and each save load: the save has the actors' ranks, so what they were before is forgotten.
     */
    void onFactionsSessionLoaded()
    {
        g_ranks.clear();
    }

    /**
     * Target » Factions over the game.
     */
    FactionsHost factionsHost(ui::RowRunner run)
    {
        return { .index =
                     [] {
                         return factionIndex(common::Await::No);
                     },
            .actor =
                [] {
                    const auto actor = pickedActor();
                    return actor ? actor->GetFormID() : 0u;
                },
            .actorName = pickedName,
            .whyNoActor =
                [] {
                    return whyNotActor(Needs::Actor);
                },
            .rank = rankOf,
            .relation = relationOf,
            .run = std::move(run) };
    }

    /**
     * For devbench's `factions`: the factions a query finds, each with the pick's rank in it, null for no pick, and how it
     * treats the player.
     */
    json readFactions(const json& args)
    {
        const auto index = factionIndex(common::Await::Yes);
        if (!index) {
            return { { "error", "the game's data is not loaded" } };
        }
        const bool membersOnly = tool::flagArg(args, "member");
        const auto limit = tool::limitArg(args, 1000);
        std::size_t total = 0;
        auto factions = json::array();
        for (const auto place : index->find(std::nullopt, search::SearchQuery(tool::textArg(args, "query", "")))) {
            const auto& listed = index->records()[place];
            const auto rank = rankOf(listed);
            if ((membersOnly && rank.value_or(NOT_MEMBER) <= NOT_MEMBER) || ++total > limit) {
                continue;
            }
            const auto relation = relationOf(listed);
            factions.push_back({ { "formId", std::format("{:08X}", listed.formId) },
                { "editorId", listed.editorId },
                { "name", listed.name },
                { "plugin", index->plugins()[listed.plugin] },
                { "localId", std::format("0x{:X}", listed.localId) },
                { "rank", rank ? json(*rank) : json(nullptr) },
                { "relation", relation ? json(cheats_tools::player::RELATION_IDS[static_cast<std::size_t>(*relation)]) : json(nullptr) } });
        }
        return { { "total", total }, { "all", index->records().size() }, { "actor", pickedName() }, { "factions", std::move(factions) } };
    }
}
