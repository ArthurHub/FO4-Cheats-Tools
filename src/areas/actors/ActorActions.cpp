#include "ActorActions.h"

#include <algorithm>
#include <format>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#include "CommonNpcs.h"
#include "Config.h"
#include "SessionSpawns.h"
#include "actors/NpcIndex.h"
#include "actors/Spawning.h"
#include "areas/GameForms.h"
#include "areas/LoadOrderScan.h"
#include "areas/pointing/PlaceWhere.h"
#include "core/common/Texts.h"
#include "core/game/Factions.h"
#include "core/game/Forms.h"
#include "core/game/GameText.h"
#include "core/game/GameUtils.h"
#include "core/game/Hostility.h"
#include "core/game/LoadOrder.h"
#include "core/game/NpcTemplates.h"
#include "core/game/Placing.h"
#include "core/game/PlayerNodes.h"
#include "core/perf/Perf.h"
#include "search/Search.h"
#include "tool/QueryArgs.h"

using cheats_tools::actors::Disposition;
using cheats_tools::actors::NpcEntry;
using cheats_tools::actors::NpcIndex;
using cheats_tools::actors::NpcType;
using cheats_tools::areas::pointing::PlaceOrigin;
using cheats_tools::areas::pointing::placeWhere;
using json = nlohmann::json;
using f4cf::game::getLoadedPlayer;

namespace
{
    using namespace cheats_tools::actions;

    // the player's own record, Fallout4.esm 0x7, left out of the NPCs
    constexpr std::uint32_t PLAYER_NPC = 0x00000007;
    // how many frames a foe waits for its AI process before it is let be, about 10 s at 90 frames a second
    constexpr int FOE_WAIT_FRAMES = 900;

    // devbench's npcs: how many it lists by default, and at most
    // the most NPCs one npcs call lists
    constexpr std::size_t MAX_LIMIT = 1000;

    /**
     * A foe whose attack on the player has not started yet, by its form ID.
     */
    struct PendingFoe
    {
        f4cf::game::DelayedAttack attack;
        std::uint32_t formId = 0;
        int framesLeft = FOE_WAIT_FRAMES;
    };

    // set once as the actions register, before any read
    std::filesystem::path g_commonNpcsFile;
    std::vector<PendingFoe> g_pendingFoes;

    /**
     * An NPC's kind by its race's actor type keywords.
     */
    NpcType typeOf(RE::TESRace* race)
    {
        if (!race) {
            return NpcType::Other;
        }
        const auto ids = f4cf::game::getKeywordEditorIds(*race);
        return cheats_tools::actors::npcTypeOf(std::vector<std::string_view>(ids.begin(), ids.end()));
    }

    /**
     * A worker: reads the load order's NPC records (copied on the game thread), leaving out records with no name or no
     * file, the player, and the character generation face presets (PresetFemale1...): a record flagged a preset and
     * not Unique. A Unique one is kept and marked, as the game's companions (Piper, Preston Garvey) carry the flag.
     */
    NpcIndex scanNpcs(const f4cf::game::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const cheats_tools::areas::LoadOrderScan scan;
        std::vector<NpcEntry> npcs;
        std::size_t presets = 0;
        std::size_t unnamed = 0;
        for (const auto npc : forms.of<RE::TESNPC>()) {
            if (!npc || npc->formID == PLAYER_NPC) {
                continue;
            }
            if (npc->IsPreset() && !npc->IsUnique()) {
                ++presets;
                continue;
            }
            const auto place = scan.placeOf(npc);
            if (!place) {
                continue;
            }
            auto name = f4cf::game::getFormName(*npc);
            if (name.empty()) {
                ++unnamed;
                continue;
            }
            const auto facts = f4cf::game::getNpcTemplateFacts(*npc);
            npcs.push_back({ .formId = npc->formID,
                .plugin = place->plugin,
                .localId = place->localId,
                .name = std::move(name),
                .type = typeOf(facts.race),
                .unique = npc->IsUnique(),
                .leveled = facts.leveled,
                .preset = npc->IsPreset(),
                .race = facts.race ? facts.race->formID : 0 });
        }
        logger::info("NPCs: {} NPCs read, {} face presets and {} with no name left out", npcs.size(), presets, unnamed);
        return NpcIndex(scan.plugins(), std::move(npcs), {});
    }

    /**
     * Reads the Common NPCs file again into the index's groups, logging what it left out or could not read.
     */
    void readCommonGroups(NpcIndex& index)
    {
        F4CF_PERF_FUNCTION();
        const auto read = cheats_tools::areas::actors::readCommonNpcs(g_commonNpcsFile);
        if (!read.error.empty()) {
            logger::warn("Common NPCs: {}", read.error);
        }
        index.setCommonGroups(read.groups);
        logger::info("Common NPCs: {} groups, {} NPCs the load order lacks, {} left out for missing what they need",
            index.commonGroups().size(),
            index.commonMissing(),
            read.skipped);
    }

    // the load order's NPCs with the Common NPCs, read on a worker from the first ask on
    cheats_tools::areas::LoadOrderIndex<NpcIndex> g_npcs(cheats_tools::areas::InSearch::Yes, [] {
        return [forms = f4cf::game::FormArrays::copy({ RE::ENUM_FORM_ID::kNPC_ })] {
            auto index = scanNpcs(forms);
            readCommonGroups(index);
            return index;
        };
    });

    /**
     * A record of the index by its plugin and local form ID; null where the index is not read or lacks it.
     */
    const NpcEntry* findNpc(const FormRef& ref, const common::Await await)
    {
        const auto index = cheats_tools::areas::actors::npcIndex(await);
        const auto place = index ? index->findForm(ref.plugin, ref.localId) : std::nullopt;
        return place ? &index->entries()[*place] : nullptr;
    }

    /**
     * What a spawn spawns, its NPC and how, as the front page names a spawn: "Raider Waster, as foes", a default one by
     * its name alone; empty where the NPC is not in the game.
     */
    std::string describeSpawn(const Params& params)
    {
        const auto& ref = params.getForm("npc");
        std::string name;
        if (const auto record = findNpc(ref, common::Await::No)) {
            name = record->name;
        } else if (const auto npc = cheats_tools::areas::formOf(ref)) {
            name = f4cf::game::getFormName(*npc);
        }
        const auto& as = params.getString("as");
        if (name.empty() || as == cheats_tools::actors::dispositionId(Disposition::Default) || !cheats_tools::actors::dispositionById(as)) {
            return name;
        }
        const auto count = params.getInt("count");
        const auto asText = common::pluralText(std::format("frontPage.spawnAs.{}", as), count > 0 ? static_cast<std::size_t>(count) : 0);
        return common::formatText("favorites.describe.spawn", name, asText);
    }

    /**
     * Sets a spawned actor's disposition: an Ally joins the player's faction, a Foe becomes the player's enemy, which
     * attacks once it can (onFrameUpdate), Default is left as its record has it. False for a Unique NPC, which keeps
     * its own.
     */
    bool applyDisposition(RE::Actor& actor, const Disposition disposition)
    {
        if (disposition == Disposition::Ally) {
            return f4cf::game::makePlayerAlly(actor);
        }
        if (disposition == Disposition::Foe) {
            const auto attack = f4cf::game::makePlayerEnemy(actor);
            if (attack) {
                g_pendingFoes.push_back({ .attack = *attack, .formId = actor.formID });
            }
            return attack.has_value();
        }
        return true;
    }

    /**
     * Spawns `count` of an NPC record from an origin, in rows facing back to it (actors::spawnSpots), each placed at its
     * own spot, on the origin's height for the game to set on the ground, and given the disposition. A Unique NPC is a copy,
     * and keeps its record's disposition.
     */
    ActionResult spawnFrom(const PlaceOrigin& origin, const NpcEntry& record, RE::TESNPC& npc, const int count, const Disposition asked)
    {
        const bool unique = npc.IsUnique();
        const auto disposition = unique ? Disposition::Default : asked;
        const float heading = origin.heading;
        std::vector<RE::ObjectRefHandle> placed;
        std::uint32_t first = 0;
        for (const auto& spot : cheats_tools::actors::spawnSpots(count)) {
            const auto offset = cheats_tools::actors::worldOffset(spot, heading);
            const RE::NiPoint3 position(origin.position.x + offset.x, origin.position.y + offset.y, origin.position.z);
            const auto handle = f4cf::game::placeInWorld(npc, position, heading + std::numbers::pi_v<float>);
            const auto reference = handle.get();
            const auto actor = reference ? reference->As<RE::Actor>() : nullptr;
            if (!actor) {
                logger::warn("Spawn: {} not placed at {:.0f}, {:.0f}, {:.0f}", record.name, position.x, position.y, position.z);
                continue;
            }
            if (!applyDisposition(*actor, disposition)) {
                logger::warn("Spawn: {} placed as a Unique NPC, {:08X}, its disposition left", record.name, actor->formID);
            }
            placed.push_back(handle);
            first = first ? first : actor->formID;
        }
        if (placed.empty()) {
            return ActionResult::failed(common::formatText("actors.spawn.failed", record.name));
        }
        const auto index = cheats_tools::areas::actors::npcIndex(common::Await::Yes);
        const auto number = cheats_tools::areas::actors::keepSpawn(
            { .record = record.formId, .name = record.name, .plugin = index->plugins()[record.plugin], .localId = record.localId, .count = count, .disposition = disposition },
            placed);
        logger::info("Spawn {}: {} of {} x {} ({:08X}) as {}", number, placed.size(), count, record.name, record.formId, cheats_tools::actors::dispositionId(disposition));
        const auto as = common::text(std::format("actors.as.{}", cheats_tools::actors::dispositionId(disposition)));
        auto result = ActionResult::done(common::formatText(unique ? "actors.spawn.doneUnique" : "actors.spawn.done", placed.size(), record.name, as));
        result.data = { { "spawn", number },
            { "placed", static_cast<int>(placed.size()) },
            { "first", std::format("0x{:08X}", first) },
            { "as", std::string(cheats_tools::actors::dispositionId(disposition)) } };
        return result;
    }

    /**
     * Spawn: an NPC of the load order, in front of the player or where they point (placeWhere, spawnFrom).
     */
    ActionResult spawn(const Params& params)
    {
        const auto player = getLoadedPlayer();
        if (!player || !player->GetParentCell()) {
            return ActionResult::refused(common::text("actors.spawn.noGame"));
        }
        const auto& ref = params.getForm("npc");
        const auto record = findNpc(ref, common::Await::Yes);
        const auto npc = record ? RE::TESForm::GetFormByID<RE::TESNPC>(record->formId) : nullptr;
        if (!npc) {
            return ActionResult::refused(cheats_tools::areas::noFormText("actors.spawn.notFound", ref));
        }
        const auto& asId = params.getString("as");
        const auto asked = cheats_tools::actors::dispositionById(asId);
        if (!asked) {
            return ActionResult::refused(common::formatText("actors.spawn.badAs", asId));
        }
        const auto count = std::clamp(params.getInt("count"), 1, cheats_tools::actors::MAX_SPAWN_COUNT);
        return placeWhere(params, record->name, [record = *record, npc, count, as = *asked](const PlaceOrigin& origin) {
            return spawnFrom(origin, record, *npc, count, as);
        });
    }

    /**
     * One NPC record as the game has it, for devbench's `npcs` with `form`, to see why the scan leaves a record out
     * or how it reads it: its name through the record's own read and as stored, its flags, its template and what the
     * template chain gives it.
     */
    json recordJson(const std::uint32_t formId)
    {
        const auto form = RE::TESForm::GetFormByID(formId);
        const auto npc = form ? form->As<RE::TESNPC>() : nullptr;
        if (!npc) {
            return { { "found", false } };
        }
        const auto plugin = f4cf::game::getPluginForm(*npc);
        const auto facts = f4cf::game::getNpcTemplateFacts(*npc);
        const auto stored = npc->fullName.c_str();
        const auto templateForm = npc->baseTemplateForm;
        return { { "found", true },
            { "formId", std::format("0x{:08X}", npc->formID) },
            { "plugin", plugin ? json(plugin->plugin) : json() },
            { "name", f4cf::game::getFormName(*npc) },
            { "storedName", stored ? f4cf::game::gameTextToUtf8(stored) : std::string() },
            { "flags", std::format("0x{:08X}", npc->actorData.actorBaseFlags.underlying()) },
            { "templateUseFlags", std::format("0x{:04X}", npc->actorData.templateUseFlags.underlying()) },
            { "template", templateForm ? std::format("0x{:08X}", templateForm->formID) : std::string() },
            { "templateType", templateForm ? std::string(templateForm->GetFormTypeString()) : std::string() },
            { "preset", npc->IsPreset() },
            { "unique", npc->IsUnique() },
            { "leveled", facts.leveled },
            { "race", facts.race ? f4cf::game::getFormName(*facts.race) : std::string() } };
    }
}

namespace cheats_tools::areas::actors
{
    /**
     * Registers Spawn, persistent: it puts actors in the world, which the save keeps. The Common NPCs are read from
     * `commonNpcsFile`.
     */
    void registerActorActions(ActionRegistry& registry, const std::filesystem::path& commonNpcsFile)
    {
        g_commonNpcsFile = commonNpcsFile;
        registry.add({ .id = SPAWN,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "npc", .type = ParamType::Form },
                { .name = "count", .type = ParamType::Int, .defaultValue = Value(1) },
                { .name = "as", .type = ParamType::String, .defaultValue = Value(std::string(cheats_tools::actors::dispositionId(Disposition::Default))) },
                cheats_tools::areas::pointing::whereParam() },
            .run = spawn,
            .pends = true,
            .describe = describeSpawn });
    }

    /**
     * The NPC records of the load order, read on a worker from the first ask once the game's data is loaded, with the
     * Common NPCs; its options set from the config at each ask, so a change shows on the next. Null before the data is
     * loaded, and while the worker reads them unless the ask waits. Game thread only.
     */
    NpcIndex* npcIndex(const common::Await await)
    {
        const auto index = g_npcs.get(await);
        if (index) {
            index->setOptions({ .oneOfEachName = g_config.oneNpcOfEachName });
        }
        return index;
    }

    /**
     * Reads the Common NPCs file again into the index, as the Spawn page opens; nothing while the NPCs are not read yet,
     * as their read reads it too.
     */
    void reloadCommonNpcs()
    {
        if (const auto index = g_npcs.get(common::Await::No)) {
            readCommonGroups(*index);
        }
    }

    /**
     * A save was loaded: the foes that waited to attack are the game's own now.
     */
    void onSessionLoaded()
    {
        g_pendingFoes.clear();
    }

    /**
     * Every frame: the foes waiting to attack the player are asked again; one gone, or waiting too long, is let be.
     */
    void onFrameUpdate()
    {
        if (!getLoadedPlayer()) {
            return;
        }
        std::erase_if(g_pendingFoes, [](PendingFoe& foe) {
            if (foe.attack.poll()) {
                return true;
            }
            if (--foe.framesLeft <= 0) {
                logger::warn("Spawn: foe {:08X} got no AI process, no combat started", foe.formId);
                return true;
            }
            return false;
        });
    }

    std::size_t pendingFoes()
    {
        return g_pendingFoes.size();
    }

    /**
     * The NPCs for devbench's `npcs`: those of a source (common, all or a plugin) and a type that `query` finds,
     * every record whatever the page lists, at most `limit`, each with its plugin and local form ID, type, flags, race,
     * how many records share its name and whether the page lists it; with `keywords`, its race's keywords; with the
     * sources, their counts as the page lists them, and the Common NPCs' groups.
     */
    json readNpcs(const json& args)
    {
        const auto index = npcIndex(common::Await::Yes);
        if (!index) {
            return tool::notLoaded();
        }
        if (const auto form = tool::formIdArg(args, "form")) {
            return recordJson(*form);
        }
        const auto sourceId = tool::textArg(args, "source", cheats_tools::actors::ALL_SOURCE);
        const auto source = index->sourceById(sourceId);
        if (!source) {
            throw std::invalid_argument(std::format("no source {}: common, all, or a plugin with NPCs", sourceId));
        }
        const auto typeId = tool::textArg(args, "type", "all");
        const auto type = cheats_tools::actors::npcTypeById(typeId);
        if (!type && typeId != "all") {
            throw std::invalid_argument(std::format("no type {}: all, or one of humans, ghouls, superMutants, synths, robots, creatures, other", typeId));
        }
        const auto query = search::SearchQuery(tool::textArg(args, "query", ""));
        const bool withKeywords = tool::flagArg(args, "keywords");

        const auto& entries = index->entries();
        std::size_t names = 0;
        std::size_t shared = 0;
        for (std::size_t place = 0; place < entries.size(); ++place) {
            names += index->isFirstOfName(place) ? 1 : 0;
            shared += index->sameNameCount(place) > 1 ? 1 : 0;
        }
        const bool oneOfEachName = index->options().oneOfEachName;
        tool::LimitedList npcs(args, MAX_LIMIT);
        for (const auto place : index->find(*source, type, query, true)) {
            if (!npcs.takes()) {
                continue;
            }
            const auto& entry = entries[place];
            const auto race = RE::TESForm::GetFormByID(entry.race);
            json item{ { "name", entry.name },
                { "plugin", index->plugins()[entry.plugin] },
                { "localId", std::format("0x{:X}", entry.localId) },
                { "formId", std::format("0x{:08X}", entry.formId) },
                { "type", cheats_tools::actors::npcTypeId(entry.type) },
                { "unique", entry.unique },
                { "leveled", entry.leveled },
                { "preset", entry.preset },
                { "sameName", index->sameNameCount(place) },
                { "listed", !oneOfEachName || index->isFirstOfName(place) },
                { "race", race ? f4cf::game::getFormName(*race) : std::string() } };
            if (withKeywords && race) {
                item["raceKeywords"] = f4cf::game::getKeywordEditorIds(*race);
            }
            npcs.add(std::move(item));
        }
        auto sources = json::array();
        for (std::size_t at = 0; at < index->sources().size(); ++at) {
            sources.push_back({ { "id", index->sourceId(at) }, { "count", index->count(at, std::nullopt) } });
        }
        auto groups = json::array();
        for (const auto& group : index->commonGroups()) {
            groups.push_back({ { "name", group.name }, { "count", group.npcs.size() } });
        }
        return { { "loaded", true },
            { "records", entries.size() },
            { "names", names },
            { "sharedName", shared },
            { "oneOfEachName", oneOfEachName },
            { "sources", std::move(sources) },
            { "commonGroups", std::move(groups) },
            { "commonMissing", index->commonMissing() },
            { "total", npcs.total() },
            { "npcs", std::move(npcs).entries() } };
    }
}
