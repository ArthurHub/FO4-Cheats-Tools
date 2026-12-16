#include "ReputationActions.h"

#include <format>
#include <unordered_map>

#include "Config.h"
#include "areas/GameForms.h"
#include "core/common/Texts.h"
#include "core/game/Factions.h"
#include "core/game/PlayerNodes.h"

using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::player::Relation;
    using cheats_tools::player::RELATION_COUNT;
    using cheats_tools::player::RELATION_IDS;

    // every faction's relation to the player as its plugin has it, read once the game's data is loaded and before a save
    // can change it, by form ID
    std::unordered_map<std::uint32_t, Relation> g_defaults;

    RE::TESFaction* playerFaction()
    {
        return RE::TESForm::GetFormByID<RE::TESFaction>(f4cf::game::PLAYER_FACTION_FORM_ID);
    }

    RE::TESFaction* factionOf(const FormRef& ref)
    {
        const auto form = cheats_tools::areas::formOf(ref);
        return form ? form->As<RE::TESFaction>() : nullptr;
    }

    /**
     * A faction's relation to the player now.
     */
    Relation relationNow(RE::TESFaction& faction)
    {
        return cheats_tools::player::relationOf(static_cast<int>(f4cf::game::getReactionToPlayer(faction)), false);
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
     * Sets how a faction treats the player (setReactionToPlayer), as Cheat Terminal's SetFactionLevel does. The game saves
     * it.
     */
    ActionResult setRelation(const Params& params)
    {
        if (!f4cf::game::isPlayerLoaded()) {
            return ActionResult::refused(common::text("player.noGame"));
        }
        const auto& ref = params.getForm("faction");
        const auto faction = factionOf(ref);
        if (!faction || !playerFaction()) {
            return ActionResult::refused(common::formatText("reputation.notFound", std::format("{:06X}", ref.localId), ref.plugin));
        }
        const auto relation = cheats_tools::player::relationAt(params.getInt("relation"));
        if (!relation) {
            return ActionResult::refused(common::formatText("reputation.badRelation", static_cast<int>(RELATION_COUNT) - 1));
        }
        const bool taken = f4cf::game::setReactionToPlayer(*faction, static_cast<RE::FIGHT_REACTION>(cheats_tools::player::fightReactionOf(*relation)));
        const auto name = cheats_tools::areas::player::factionName(*faction);
        const auto now = relationNow(*faction);
        logger::info("Reputation: {} set to {}, reads {}", name, RELATION_IDS[static_cast<std::size_t>(*relation)], RELATION_IDS[static_cast<std::size_t>(now)]);
        if (!taken) {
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
        if (!form || !playerFaction() || !f4cf::game::isPlayerLoaded()) {
            return std::nullopt;
        }
        return relationNow(*form);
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
