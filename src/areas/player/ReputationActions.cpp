#include "ReputationActions.h"

#include <format>
#include <unordered_map>

#include "Config.h"
#include "areas/GameForms.h"
#include "core/common/Texts.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::player::Relation;
    using cheats_tools::player::RELATION_COUNT;
    using cheats_tools::player::RELATION_IDS;

    // Fallout4.esm's PlayerFaction, which a faction's reaction toward is how it treats the player (Cheat Terminal's
    // SetFactionLevel sets it against this one)
    constexpr std::uint32_t PLAYER_FACTION = 0x0001C21C;

    // every faction's relation to the player as its plugin has it, read once the game's data is loaded and before a save
    // can change it, by form ID
    std::unordered_map<std::uint32_t, Relation> g_defaults;

    RE::TESFaction* playerFaction()
    {
        return RE::TESForm::GetFormByID<RE::TESFaction>(PLAYER_FACTION);
    }

    bool playerLoaded()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData;
    }

    RE::TESFaction* factionOf(const FormRef& ref)
    {
        const auto form = cheats_tools::areas::formOf(ref);
        return form ? form->As<RE::TESFaction>() : nullptr;
    }

    /**
     * A faction's relation to the player now: its fight reaction toward the player's faction, read from its own data
     * (Papyrus GetFactionReaction reports Friend as Neutral), Enemy wherever it holds the player an enemy or expelled.
     * GetPCAnEnemy is the engine's own read, which also lets an enemy flag whose time is up go.
     */
    Relation relationNow(RE::TESFaction& faction, const RE::TESFaction& player)
    {
        const bool enemy = faction.GetPCAnEnemy() || faction.IsPlayerExpelled();
        return cheats_tools::player::relationOf(static_cast<int>(faction.GetFightReaction(&player)), enemy);
    }

    /**
     * A faction's relation as its record has it, the flags read as they are, with no engine call.
     */
    Relation relationOfRecord(const RE::TESFaction& faction, const RE::TESFaction& player)
    {
        const bool enemy = (faction.data.flags & (RE::FACTION_DATA::kPlayerEnemy | RE::FACTION_DATA::kPlayerExpelled)) != 0;
        return cheats_tools::player::relationOf(static_cast<int>(faction.GetFightReaction(&player)), enemy);
    }

    std::string relationText(const Relation relation)
    {
        return common::text(std::string("reputation.relation.") + RELATION_IDS[static_cast<std::size_t>(relation)]);
    }

    /**
     * Sets how a faction treats the player as Cheat Terminal's SetFactionLevel does, through the engine calls behind
     * Papyrus: the reaction both ways (Faction.SetEnemy / SetAlly: TESFaction::SetFactionFightReaction), the player
     * an enemy and expelled for Enemy and neither otherwise (SetPlayerEnemy, SetPlayerExpelled), then the actors' cached
     * reactions dropped, so it shows at once. The game saves it.
     */
    ActionResult setRelation(const Params& params)
    {
        if (!playerLoaded()) {
            return ActionResult::refused(common::text("player.noGame"));
        }
        const auto& ref = params.getForm("faction");
        const auto faction = factionOf(ref);
        const auto player = playerFaction();
        if (!faction || !player) {
            return ActionResult::refused(common::formatText("reputation.notFound", std::format("{:06X}", ref.localId), ref.plugin));
        }
        const auto relation = cheats_tools::player::relationAt(params.getInt("relation"));
        if (!relation) {
            return ActionResult::refused(common::formatText("reputation.badRelation", static_cast<int>(RELATION_COUNT) - 1));
        }
        const auto reaction = static_cast<RE::FIGHT_REACTION>(cheats_tools::player::fightReactionOf(*relation));
        faction->SetFactionFightReaction(player, reaction);
        player->SetFactionFightReaction(faction, reaction);
        const bool enemy = *relation == Relation::Enemy;
        faction->SetPCAnEnemy(enemy, true);
        faction->SetFlag(RE::FACTION_DATA::kPlayerExpelled, enemy);
        if (const auto processLists = RE::ProcessLists::GetSingleton()) {
            processLists->ClearCachedFactionFightReactions();
        }
        const auto name = cheats_tools::areas::player::factionName(*faction);
        const auto now = relationNow(*faction, *player);
        logger::info("Reputation: {} set to {}, reads {}", name, RELATION_IDS[static_cast<std::size_t>(*relation)], RELATION_IDS[static_cast<std::size_t>(now)]);
        if (now != *relation) {
            return ActionResult::failed(common::formatText("reputation.notTaken", name, relationText(now), relationText(*relation)));
        }
        auto result = ActionResult::done(common::formatText("reputation.done", name, relationText(*relation)));
        result.data = { { "relation", RELATION_IDS[static_cast<std::size_t>(*relation)] } };
        return result;
    }
}

namespace cheats_tools::areas::player
{
    /**
     * A faction's name as the game has it, else its editor ID, else its form ID.
     */
    std::string factionName(RE::TESFaction& faction)
    {
        if (const auto name = RE::TESFullName::GetFullName(faction); !name.empty()) {
            return std::string(name);
        }
        if (const char* editorId = faction.GetFormEditorID(); editorId && *editorId) {
            return editorId;
        }
        return std::format("{:08X}", faction.GetFormID());
    }

    /**
     * Registers the faction relation's set, persistent: no favorite and no last action, a faction being reached from its
     * row.
     */
    void registerReputationActions(ActionRegistry& registry)
    {
        registry.add({ .id = SET_RELATION,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "faction", .type = ParamType::Form, .target = true }, { .name = "relation", .type = ParamType::Int } },
            .run = setRelation,
            .favorite = false,
            .rerun = false });
    }

    /**
     * Once the game's data is loaded, before a save is: every faction's relation to the player as its plugin has it, the
     * rows' default, so a faction added to the file has its own too.
     */
    void onReputationGameDataLoaded()
    {
        g_defaults.clear();
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        const auto player = playerFaction();
        if (!dataHandler || !player) {
            return;
        }
        for (const auto faction : dataHandler->GetFormArray<RE::TESFaction>()) {
            if (faction) {
                g_defaults[faction->GetFormID()] = relationOfRecord(*faction, *player);
            }
        }
        logger::info("Reputation: {} factions' defaults read", g_defaults.size());
    }

    /**
     * Whether an entry of the file names a faction of the load order.
     */
    bool factionLoaded(const ReputationFaction& faction)
    {
        return factionOf({ .plugin = faction.plugin, .localId = faction.localId }) != nullptr;
    }

    /**
     * How a faction of the file treats the player now; none where it is not in the load order or no player is loaded.
     */
    std::optional<Relation> readRelation(const ReputationFaction& faction)
    {
        const auto form = factionOf({ .plugin = faction.plugin, .localId = faction.localId });
        const auto player = playerFaction();
        if (!form || !player || !playerLoaded()) {
            return std::nullopt;
        }
        return relationNow(*form, *player);
    }

    /**
     * How a faction of the file treats the player as its plugin has it; none where it is not in the load order or was
     * not read.
     */
    std::optional<Relation> defaultRelation(const ReputationFaction& faction)
    {
        const auto form = factionOf({ .plugin = faction.plugin, .localId = faction.localId });
        if (!form) {
            return std::nullopt;
        }
        const auto found = g_defaults.find(form->GetFormID());
        return found != g_defaults.end() ? std::optional(found->second) : std::nullopt;
    }

    /**
     * For devbench's `reputation`: the file's factions, each its name, section, plugin, form, whether loaded, its
     * relation now and its default, and the raw reaction toward the player's faction and its flags behind them.
     */
    json readReputationQuery()
    {
        const auto read = readReputation(modFolder() / REPUTATION_FILE);
        const auto player = playerFaction();
        json factions = json::array();
        for (const auto& entry : read.factions) {
            json item{ { "name", entry.name },
                { "section", entry.section },
                { "plugin", entry.plugin },
                { "localId", std::format("0x{:06X}", entry.localId) },
                { "loaded", false } };
            if (const auto form = factionOf({ .plugin = entry.plugin, .localId = entry.localId })) {
                item["loaded"] = true;
                item["formId"] = std::format("{:08X}", form->GetFormID());
                item["editorId"] = form->GetFormEditorID() ? form->GetFormEditorID() : "";
                if (player) {
                    item["reaction"] = static_cast<int>(form->GetFightReaction(player));
                    item["reactionBack"] = static_cast<int>(player->GetFightReaction(form));
                }
                item["flags"] = std::format("0x{:X}", form->data.flags);
                item["playerEnemyFlag"] = (form->data.flags & RE::FACTION_DATA::kPlayerEnemy) != 0;
                item["expelled"] = form->IsPlayerExpelled();
                const auto now = readRelation(entry);
                const auto byDefault = defaultRelation(entry);
                item["relation"] = now ? json(RELATION_IDS[static_cast<std::size_t>(*now)]) : json();
                item["default"] = byDefault ? json(RELATION_IDS[static_cast<std::size_t>(*byDefault)]) : json();
            }
            factions.push_back(std::move(item));
        }
        return { { "factions", factions }, { "skipped", read.skipped }, { "error", read.error }, { "defaultsRead", g_defaults.size() } };
    }
}
