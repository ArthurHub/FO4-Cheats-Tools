#include "ActorActions.h"

#include <algorithm>
#include <ctime>
#include <format>
#include <numbers>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "CommonNpcs.h"
#include "Config.h"
#include "actors/NpcIndex.h"
#include "actors/SpawnRegistry.h"
#include "actors/Spawning.h"
#include "areas/GameForms.h"
#include "core/common/Texts.h"
#include "core/game/GameUtils.h"
#include "core/perf/Perf.h"
#include "items/GameText.h"
#include "search/Search.h"
#include "tool/QueryArgs.h"

using cheats_tools::actors::Disposition;
using cheats_tools::actors::NpcEntry;
using cheats_tools::actors::NpcIndex;
using cheats_tools::actors::NpcType;
using cheats_tools::actors::SpawnKind;
using json = nlohmann::json;

namespace
{
    using namespace cheats_tools::actions;

    // PlayerFaction, Fallout4.esm 0x1C21C: the faction an ally joins
    constexpr std::uint32_t PLAYER_FACTION = 0x0001C21C;
    // RaiderFaction, Fallout4.esm 0x1CBED: the faction a foe joins, hostile to the player and the player's allies
    constexpr std::uint32_t RAIDER_FACTION = 0x0001CBED;
    // the player's own record, Fallout4.esm 0x7, left out of the NPCs
    constexpr std::uint32_t PLAYER_NPC = 0x00000007;
    // a template chain is followed this deep at most, as a mod's chain may loop
    constexpr int MAX_TEMPLATE_DEPTH = 16;
    // Aggressive: attacks the enemies it sees, the least a foe has
    constexpr float FOE_AGGRESSION = 1.0f;
    // how many frames a foe waits for its AI process before it is let be, about 10 s at 90 frames a second
    constexpr int FOE_WAIT_FRAMES = 900;

    // devbench's npcs: how many it lists by default, and at most
    // the most NPCs one npcs call lists
    constexpr std::size_t MAX_LIMIT = 1000;

    /**
     * A foe waiting for its AI process, which a newly placed actor gets on a later frame, to start combat with the
     * player.
     */
    struct PendingFoe
    {
        RE::ObjectRefHandle handle;
        int framesLeft = FOE_WAIT_FRAMES;
    };

    bool g_gameDataLoaded = false;
    // set once as the actions register, before any read
    std::filesystem::path g_commonNpcsFile;
    // the session's spawns, the session tracker's, set at load
    cheats_tools::actors::SpawnRegistry* g_spawns = nullptr;
    // a handle for each reference the registry holds, by its form ID: a runtime form ID is given again once its
    // reference is deleted, so the handle tells whether the form ID still names the reference spawned
    std::unordered_map<std::uint32_t, RE::ObjectRefHandle> g_handles;
    std::vector<PendingFoe> g_pendingFoes;

    RE::PlayerCharacter* loadedPlayer()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData ? player : nullptr;
    }

    /**
     * A reference the registry holds, by its form ID, while it is the one spawned; null once it is gone.
     */
    RE::TESObjectREFR* spawnedReference(const std::uint32_t formId)
    {
        const auto found = g_handles.find(formId);
        const auto reference = found == g_handles.end() ? nullptr : found->second.get().get();
        return reference && reference->formID == formId ? reference : nullptr;
    }

    /**
     * The form ID of the power armor frame the player is in, 0 for none: the frame's handle in the player's
     * ExtraPowerArmor while the engine says the player is in power armor. Entering disables the frame's reference, and
     * the player's lastUsedPowerArmor stays empty while it is worn, so neither tells it.
     */
    std::uint32_t wornFrameId()
    {
        // ExtraPowerArmor is what PowerArmor::ActorInPowerArmor looks for on the actor (VR 0x1409BF5D0)
        const auto player = loadedPlayer();
        if (!player || !player->extraList || !RE::PowerArmor::ActorInPowerArmor(*player)) {
            return 0;
        }
        const auto extra = player->extraList->GetByType<RE::ExtraPowerArmor>();
        if (!extra) {
            return 0;
        }
        const auto frame = extra->frame.get();
        return frame ? frame->formID : 0;
    }

    /**
     * Whether a spawned reference is gone for the registry: no longer there, deleted, or disabled by other means (the
     * console's disable, a script), as Remove disables it and drops it at once; the frame the player is in (`worn`)
     * stays, whatever entering it did to its reference.
     */
    bool spawnGone(const std::uint32_t formId, const std::uint32_t worn)
    {
        const auto reference = spawnedReference(formId);
        return !reference || reference->IsDeleted() || (reference->IsDisabled() && formId != worn);
    }

    /**
     * Where the player is, as a spawn's help line has it: the location's name, else the cell's, else the worldspace's.
     */
    std::string placeName(RE::PlayerCharacter& player)
    {
        if (const auto location = player.GetCurrentLocation()) {
            if (auto name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*location, false)); !name.empty()) {
                return name;
            }
        }
        const auto cell = player.GetParentCell();
        if (!cell) {
            return {};
        }
        if (auto name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*cell, false)); !name.empty() || cell->IsInterior()) {
            return name;
        }
        return cell->worldSpace ? cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*cell->worldSpace, false)) : std::string();
    }

    /**
     * The computer's local time now, hours and minutes, as a spawn's help line has it.
     */
    std::string timeNow()
    {
        const auto now = std::time(nullptr);
        std::tm local{};
        localtime_s(&local, &now);
        return std::format("{:02}:{:02}", local.tm_hour, local.tm_min);
    }

    // what another area does with a reference of its kind before it is removed (a settler taken out of its settlement)
    std::function<void(SpawnKind, RE::TESObjectREFR&)> g_beforeRemove;

    /**
     * Removes spawned references, as the console's disable and markfordelete: disabled at once, and deleted by the game
     * when it can; one already gone is skipped. A kind another area placed has its own step first (setBeforeRemove).
     * Answers how many were removed.
     */
    int removeReferences(const std::vector<std::uint32_t>& formIds, const SpawnKind kind = SpawnKind::Npc)
    {
        int removed = 0;
        for (const auto formId : formIds) {
            const auto reference = spawnedReference(formId);
            g_handles.erase(formId);
            if (!reference || reference->IsDeleted()) {
                continue;
            }
            if (g_beforeRemove && (kind == SpawnKind::Settler || kind == SpawnKind::Workbench)) {
                g_beforeRemove(kind, *reference);
            }
            reference->Disable();
            reference->SetWantsDelete(true);
            ++removed;
        }
        return removed;
    }

    /**
     * The result of a removal: a sentence for the actors (one, more), one for the power armor frames, one for none, and
     * where the frame the player is in was kept, that it stays.
     */
    ActionResult removedResult(const int actors, const int frames = 0, const bool keptWorn = false, const int benches = 0)
    {
        std::vector<std::string> sentences;
        if (actors > 0) {
            sentences.push_back(common::pluralText("actors.removeSpawned.done", actors, actors));
        }
        if (frames > 0) {
            sentences.push_back(common::pluralText("actors.removeSpawned.frames", frames, frames));
        }
        if (benches > 0) {
            sentences.push_back(common::pluralText("actors.removeSpawned.benches", benches, benches));
        }
        if (sentences.empty()) {
            sentences.push_back(common::text("actors.removeSpawned.none"));
        }
        if (keptWorn) {
            sentences.push_back(common::text("actors.removeSpawned.wornKept"));
        }
        std::string message;
        for (const auto& sentence : sentences) {
            message += (message.empty() ? "" : " ") + sentence;
        }
        auto result = ActionResult::done(message);
        result.data = { { "removed", actors + frames + benches }, { "frames", frames }, { "benches", benches }, { "keptWorn", keptWorn } };
        return result;
    }

    /**
     * The editor IDs of a form's keywords.
     */
    std::vector<std::string> keywordIds(RE::TESForm& form)
    {
        std::vector<std::string> ids;
        if (const auto keywords = form.As<RE::BGSKeywordForm>()) {
            keywords->ForEachKeyword([&](RE::BGSKeyword* keyword) {
                ids.emplace_back(keyword->formEditorID.c_str());
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        return ids;
    }

    /**
     * An NPC's kind by its race's actor type keywords.
     */
    NpcType typeOf(RE::TESRace* race)
    {
        if (!race) {
            return NpcType::Other;
        }
        const auto ids = keywordIds(*race);
        return cheats_tools::actors::npcTypeOf(std::vector<std::string_view>(ids.begin(), ids.end()));
    }

    /**
     * What an NPC's template chain gives it: whether it is leveled (the chain reaches a leveled list, from which the
     * game picks the variant for the player's level) and its race (the record's own, or its template's while the
     * template gives its traits, a leveled list's first NPC standing for the list).
     */
    struct TemplateFacts
    {
        bool leveled = false;
        RE::TESRace* race = nullptr;
    };

    /**
     * A template form as an NPC: itself, or a leveled list's first NPC entry, lists followed into lists.
     */
    RE::TESNPC* templateNpc(RE::TESForm* form, int depth = 0)
    {
        if (!form || depth >= MAX_TEMPLATE_DEPTH) {
            return nullptr;
        }
        if (const auto npc = form->As<RE::TESNPC>()) {
            return npc;
        }
        if (!form->Is(RE::ENUM_FORM_ID::kLVLN)) {
            return nullptr;
        }
        const auto list = static_cast<RE::TESLevCharacter*>(form);
        for (std::int32_t i = 0; list->leveledLists && i < list->baseListCount; ++i) {
            if (const auto npc = templateNpc(list->leveledLists[i].form, depth + 1)) {
                return npc;
            }
        }
        return nullptr;
    }

    TemplateFacts templateFacts(RE::TESNPC& npc)
    {
        using UseFlag = RE::ACTOR_BASE_DATA::TEMPLATE_USE_FLAG;
        TemplateFacts facts{ .race = npc.formRace };
        bool traitsFromTemplate = true;
        RE::TESNPC* current = &npc;
        for (int depth = 0; depth < MAX_TEMPLATE_DEPTH && current; ++depth) {
            const auto next = current->baseTemplateForm;
            if (!next || current->actorData.templateUseFlags.underlying() == 0) {
                break;
            }
            traitsFromTemplate = traitsFromTemplate && current->actorData.templateUseFlags.all(UseFlag::kTraits);
            facts.leveled = facts.leveled || next->Is(RE::ENUM_FORM_ID::kLVLN);
            current = templateNpc(next);
            if (current && traitsFromTemplate && current->formRace) {
                facts.race = current->formRace;
            }
        }
        return facts;
    }

    /**
     * A worker: reads the load order's NPC records (copied on the game thread), leaving out records with no name or no
     * file, the player, and the character generation face presets (PresetFemale1...): a record flagged a preset and
     * not Unique. A Unique one is kept and marked, as the game's companions (Piper, Preston Garvey) carry the flag.
     */
    NpcIndex scanNpcs(const cheats_tools::areas::FormArrays& forms)
    {
        F4CF_PERF_FUNCTION();
        const auto dataHandler = RE::TESDataHandler::GetSingleton();
        if (!dataHandler) {
            logger::warn("NPCs: no data handler, no NPCs read");
            return {};
        }
        const auto ranks = cheats_tools::areas::pluginRanks(*dataHandler);
        std::vector<std::string> plugins(ranks.size());
        for (const auto& [name, rank] : ranks) {
            plugins[rank] = name;
        }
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
            const auto plugin = cheats_tools::areas::pluginOf(*npc);
            if (!plugin) {
                continue;
            }
            auto name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*npc, false));
            if (name.empty()) {
                ++unnamed;
                continue;
            }
            const auto rank = ranks.find(plugin->first);
            if (rank == ranks.end()) {
                continue;
            }
            const auto facts = templateFacts(*npc);
            npcs.push_back({ .formId = npc->formID,
                .plugin = rank->second,
                .localId = plugin->second,
                .name = std::move(name),
                .type = typeOf(facts.race),
                .unique = npc->IsUnique(),
                .leveled = facts.leveled,
                .preset = npc->IsPreset(),
                .race = facts.race ? facts.race->formID : 0 });
        }
        logger::info("NPCs: {} NPCs read, {} face presets and {} with no name left out", npcs.size(), presets, unnamed);
        return NpcIndex(std::move(plugins), std::move(npcs), {});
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
    cheats_tools::areas::LoadOrderIndex<NpcIndex> g_npcs([] {
        return [forms = cheats_tools::areas::FormArrays::copy({ RE::ENUM_FORM_ID::kNPC_ })] {
            auto index = scanNpcs(forms);
            readCommonGroups(index);
            return index;
        };
    });

    /**
     * Adds the factions an NPC record gives its actors: its own, and while it takes its factions from its template,
     * the template's, a leveled list's every NPC standing for the variant the game may pick.
     */
    void collectFactions(RE::TESForm* form, std::vector<RE::TESFaction*>& factions, std::vector<RE::TESForm*>& visited, const int depth = 0)
    {
        if (!form || depth >= MAX_TEMPLATE_DEPTH || std::ranges::find(visited, form) != visited.end()) {
            return;
        }
        visited.push_back(form);
        if (form->Is(RE::ENUM_FORM_ID::kLVLN)) {
            const auto list = static_cast<RE::TESLevCharacter*>(form);
            for (std::int32_t i = 0; list->leveledLists && i < list->baseListCount; ++i) {
                collectFactions(list->leveledLists[i].form, factions, visited, depth + 1);
            }
            return;
        }
        const auto npc = form->As<RE::TESNPC>();
        if (!npc) {
            return;
        }
        for (const auto& rank : npc->factions) {
            if (rank.faction && std::ranges::find(factions, rank.faction) == factions.end()) {
                factions.push_back(rank.faction);
            }
        }
        if (npc->actorData.templateUseFlags.all(RE::ACTOR_BASE_DATA::TEMPLATE_USE_FLAG::kFactions)) {
            collectFactions(npc->baseTemplateForm, factions, visited, depth + 1);
        }
    }

    /**
     * Takes a spawned actor out of every faction its record gives it, and puts it in one faction at rank 0: the game
     * settles a faction conflict for the friendliest relation, so the actor keeps none of its own.
     */
    void joinOnly(RE::Actor& actor, const std::uint32_t factionId)
    {
        std::vector<RE::TESFaction*> factions;
        std::vector<RE::TESForm*> visited;
        collectFactions(actor.GetObjectReference(), factions, visited);
        for (const auto faction : factions) {
            if (faction->formID != factionId) {
                actor.SetFactionRank(faction, -1);
            }
        }
        if (const auto faction = RE::TESForm::GetFormByID<RE::TESFaction>(factionId)) {
            actor.SetFactionRank(faction, 0);
        } else {
            logger::warn("Spawn: no faction {:08X} to join", factionId);
        }
    }

    /**
     * A record of the index by its plugin and local form ID; null where the index is not read or lacks it.
     */
    const NpcEntry* findNpc(const FormRef& ref, const cheats_tools::areas::Await await)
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
        if (const auto record = findNpc(ref, cheats_tools::areas::Await::No)) {
            name = record->name;
        } else if (const auto npc = cheats_tools::areas::formOf(ref)) {
            name = cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*npc, false));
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
     * Sets a spawned actor's disposition on the actor alone, never on a base record (the caller leaves a Unique NPC
     * as it is, whose faction changes the game writes to its record). Ally: out of its record's factions and into
     * PlayerFaction. Foe: out of its record's factions and into RaiderFaction, hostile to the player and the player's
     * allies and not to other foes, with Aggression raised to Aggressive so one that would flee comes at the player,
     * and combat with the player started once its AI process is up (onFrameUpdate). Default: nothing.
     */
    void applyDisposition(RE::Actor& actor, const Disposition disposition)
    {
        if (disposition == Disposition::Ally) {
            joinOnly(actor, PLAYER_FACTION);
        } else if (disposition == Disposition::Foe) {
            joinOnly(actor, RAIDER_FACTION);
            const auto aggression = RE::ActorValue::GetSingleton()->aggression;
            if (aggression && actor.GetActorValue(*aggression) < FOE_AGGRESSION) {
                actor.SetBaseActorValue(*aggression, FOE_AGGRESSION);
            }
            g_pendingFoes.push_back({ .handle = actor.GetHandle() });
        }
    }

    /**
     * Spawns `count` of an NPC record in front of the player, in rows facing the player (actors::spawnSpots), each
     * placed as the console's placeatme places it (ScriptUtil::PlaceAtMeFunctionBase) at its own spot, on the
     * player's height for the game to set on the ground, and given the disposition. A Unique NPC is a copy, and keeps
     * its record's disposition.
     */
    ActionResult spawn(const Params& params)
    {
        const auto player = loadedPlayer();
        if (!player || !player->GetParentCell()) {
            return ActionResult::refused(common::text("actors.spawn.noGame"));
        }
        const auto& ref = params.getForm("npc");
        const auto record = findNpc(ref, cheats_tools::areas::Await::Yes);
        const auto npc = record ? RE::TESForm::GetFormByID<RE::TESNPC>(record->formId) : nullptr;
        if (!npc) {
            return ActionResult::refused(common::formatText("actors.spawn.notFound", std::format("0x{:X}", ref.localId), ref.plugin));
        }
        const auto& asId = params.getString("as");
        const auto asked = cheats_tools::actors::dispositionById(asId);
        if (!asked) {
            return ActionResult::refused(common::formatText("actors.spawn.badAs", asId));
        }
        const bool unique = npc->IsUnique();
        const auto disposition = unique ? Disposition::Default : *asked;
        const auto count = std::clamp(params.getInt("count"), 1, cheats_tools::actors::MAX_SPAWN_COUNT);

        const auto origin = player->GetPosition();
        const float heading = player->data.angle.z;
        RE::NiPoint3 facing(0.0f, 0.0f, heading + std::numbers::pi_v<float>);
        int placed = 0;
        std::uint32_t first = 0;
        std::vector<std::uint32_t> references;
        for (const auto& spot : cheats_tools::actors::spawnSpots(count)) {
            const auto offset = cheats_tools::actors::worldOffset(spot, heading);
            RE::NiPoint3 position(origin.x + offset.x, origin.y + offset.y, origin.z);
            const auto handle = RE::ScriptUtil::PlaceAtMeFunctionBase(player, npc, 1, position, facing, 1.0f, false, false);
            const auto reference = handle.get();
            const auto actor = reference ? reference->As<RE::Actor>() : nullptr;
            if (!actor) {
                logger::warn("Spawn: {} not placed at {:.0f}, {:.0f}, {:.0f}", record->name, position.x, position.y, position.z);
                continue;
            }
            if (actor->GetNPC() && actor->GetNPC()->IsUnique() && !unique) {
                logger::warn("Spawn: {} placed as the Unique {:08X}, its disposition left", record->name, actor->GetNPC()->formID);
            } else {
                applyDisposition(*actor, disposition);
            }
            g_handles.insert_or_assign(actor->formID, handle);
            references.push_back(actor->formID);
            first = first ? first : actor->formID;
            ++placed;
        }
        if (placed == 0) {
            return ActionResult::failed(common::formatText("actors.spawn.failed", record->name));
        }
        const auto index = cheats_tools::areas::actors::npcIndex(cheats_tools::areas::Await::Yes);
        const auto number = g_spawns->add({ .record = record->formId,
            .name = record->name,
            .plugin = index->plugins()[record->plugin],
            .localId = record->localId,
            .count = count,
            .disposition = disposition,
            .when = timeNow(),
            .where = placeName(*player),
            .references = std::move(references) });
        logger::info("Spawn {}: {} of {} x {} ({:08X}) as {}", number, placed, count, record->name, record->formId, cheats_tools::actors::dispositionId(disposition));
        const auto as = common::text(std::format("actors.as.{}", cheats_tools::actors::dispositionId(disposition)));
        auto result = ActionResult::done(common::formatText(unique ? "actors.spawn.doneUnique" : "actors.spawn.done", placed, record->name, as));
        result.data = { { "spawn", number },
            { "placed", placed },
            { "first", std::format("0x{:08X}", first) },
            { "as", std::string(cheats_tools::actors::dispositionId(disposition)) } };
        return result;
    }

    /**
     * Removes one spawn of the session, by its number: each of its actors still there (removeReferences). Refused for
     * a number not listed, as one already removed or gone.
     */
    ActionResult removeSpawn(const Params& params)
    {
        if (!loadedPlayer()) {
            return ActionResult::refused(common::text("actors.spawn.noGame"));
        }
        const auto number = params.getInt("spawn");
        const auto spawn = g_spawns->find(number);
        if (!spawn) {
            return ActionResult::refused(common::formatText("actors.removeSpawn.notFound", number));
        }
        const auto worn = wornFrameId();
        if (worn != 0 && std::ranges::contains(spawn->references, worn)) {
            return ActionResult::refused(common::text("actors.removeSpawn.worn"));
        }
        const auto name = spawn->name;
        const auto kind = spawn->kind;
        const auto removed = removeReferences(*g_spawns->remove(number), kind);
        logger::info("Spawn {}: {} x {} removed", number, removed, name);
        if ((kind == SpawnKind::PowerArmor || kind == SpawnKind::Workbench) && removed > 0) {
            auto result = ActionResult::done(common::formatText("actors.removeSpawn.frameDone", name));
            result.data = { { "removed", removed }, { "frames", kind == SpawnKind::PowerArmor ? removed : 0 }, { "keptWorn", false } };
            return result;
        }
        return removedResult(removed);
    }

    /**
     * Removes every spawn of the session (removeReferences), and nothing the mod did not spawn, but the power armor
     * frame the player is in, which stays listed.
     */
    ActionResult removeSpawned(const Params&)
    {
        if (!loadedPlayer()) {
            return ActionResult::refused(common::text("actors.spawn.noGame"));
        }
        const auto worn = wornFrameId();
        const auto keep = [worn](const cheats_tools::actors::Spawn& spawn) {
            return worn != 0 && std::ranges::contains(spawn.references, worn);
        };
        std::vector<std::uint32_t> actors;
        std::vector<std::uint32_t> frames;
        std::vector<std::uint32_t> settlers;
        std::vector<std::uint32_t> benches;
        bool keptWorn = false;
        for (const auto& spawn : g_spawns->spawns()) {
            if (keep(spawn)) {
                keptWorn = true;
                continue;
            }
            auto& into = spawn.kind == SpawnKind::PowerArmor ? frames : spawn.kind == SpawnKind::Settler ? settlers : spawn.kind == SpawnKind::Workbench ? benches : actors;
            into.insert(into.end(), spawn.references.begin(), spawn.references.end());
        }
        g_spawns->removeAll(keep);
        const auto removedActors = removeReferences(actors) + removeReferences(settlers, SpawnKind::Settler);
        const auto removedFrames = removeReferences(frames);
        const auto removedBenches = removeReferences(benches, SpawnKind::Workbench);
        g_pendingFoes.clear();
        logger::info("Spawn: {} spawned actors, {} power armor frames and {} workbenches removed{}",
            removedActors,
            removedFrames,
            removedBenches,
            keptWorn ? ", the worn frame kept" : "");
        return removedResult(removedActors, removedFrames, keptWorn, removedBenches);
    }

    /**
     * An actor's faction ranks as the game reads them for devbench: each faction its record gives it, PlayerFaction
     * and RaiderFaction, with the actor's rank, negative for not a member.
     */
    json factionsJson(RE::Actor& actor)
    {
        std::vector<RE::TESFaction*> factions;
        std::vector<RE::TESForm*> visited;
        collectFactions(actor.GetObjectReference(), factions, visited);
        for (const auto id : { PLAYER_FACTION, RAIDER_FACTION }) {
            const auto faction = RE::TESForm::GetFormByID<RE::TESFaction>(id);
            if (faction && std::ranges::find(factions, faction) == factions.end()) {
                factions.push_back(faction);
            }
        }
        auto answer = json::array();
        for (const auto faction : factions) {
            answer.push_back({ { "faction", std::format("0x{:08X}", faction->formID) },
                { "name", cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*faction, false)) },
                { "rank", actor.GetFactionRank(faction, false) } });
        }
        return answer;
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
        const auto plugin = cheats_tools::areas::pluginOf(*npc);
        const auto facts = templateFacts(*npc);
        const auto stored = npc->fullName.c_str();
        const auto templateForm = npc->baseTemplateForm;
        return { { "found", true },
            { "formId", std::format("0x{:08X}", npc->formID) },
            { "plugin", plugin ? json(plugin->first) : json() },
            { "name", cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*npc, false)) },
            { "storedName", stored ? cheats_tools::items::gameTextToUtf8(stored) : std::string() },
            { "flags", std::format("0x{:08X}", npc->actorData.actorBaseFlags.underlying()) },
            { "templateUseFlags", std::format("0x{:04X}", npc->actorData.templateUseFlags.underlying()) },
            { "template", templateForm ? std::format("0x{:08X}", templateForm->formID) : std::string() },
            { "templateType", templateForm ? std::string(templateForm->GetFormTypeString()) : std::string() },
            { "preset", npc->IsPreset() },
            { "unique", npc->IsUnique() },
            { "leveled", facts.leveled },
            { "race", facts.race ? cheats_tools::items::gameTextToUtf8(RE::TESFullName::GetFullName(*facts.race, false)) : std::string() } };
    }
}

namespace cheats_tools::areas::actors
{
    /**
     * Registers the actor actions, each persistent: a spawn puts actors in the world, which the save keeps, and Remove
     * spawned takes away the mod's own. The Common NPCs are read from `commonNpcsFile`; the spawns are kept in `spawns`,
     * the session tracker's.
     */
    void registerActorActions(ActionRegistry& registry, const std::filesystem::path& commonNpcsFile, cheats_tools::actors::SpawnRegistry& spawns)
    {
        g_commonNpcsFile = commonNpcsFile;
        g_spawns = &spawns;
        registry.add({ .id = SPAWN,
            .actionClass = ActionClass::Persistent,
            .params = { { .name = "npc", .type = ParamType::Form },
                { .name = "count", .type = ParamType::Int, .defaultValue = Value(1) },
                { .name = "as", .type = ParamType::String, .defaultValue = Value(std::string(cheats_tools::actors::dispositionId(Disposition::Default))) } },
            .run = spawn,
            .describe = describeSpawn });
        registry.add(
            { .id = REMOVE_SPAWN, .actionClass = ActionClass::Persistent, .params = { { .name = "spawn", .type = ParamType::Int } }, .run = removeSpawn, .favorite = false });
        registry.add({ .id = REMOVE_SPAWNED, .actionClass = ActionClass::Persistent, .run = removeSpawned, .favorite = false });
    }

    /**
     * Keeps references another area placed as a spawn of the session, as Spawn keeps its actors: each reference still
     * there, with a handle so a form ID given again is not taken for it, and when and where the player is now. Answers
     * its number, 0 where nothing is kept (no reference left).
     */
    int addPlaced(cheats_tools::actors::Spawn spawn, const std::vector<RE::ObjectRefHandle>& placed)
    {
        const auto player = loadedPlayer();
        if (!g_spawns || !player) {
            return 0;
        }
        for (const auto& handle : placed) {
            if (const auto reference = handle.get()) {
                g_handles.insert_or_assign(reference->formID, handle);
                spawn.references.push_back(reference->formID);
            }
        }
        spawn.when = timeNow();
        spawn.where = placeName(*player);
        const auto number = g_spawns->add(std::move(spawn));
        logger::info("Spawn {}: {} placed", number, number ? g_spawns->find(number)->name : std::string());
        return number;
    }

    /**
     * What World » Workshops does before a settler or a workbench it placed is removed: taking it out of its settlement.
     */
    void setBeforeRemove(std::function<void(SpawnKind kind, RE::TESObjectREFR& reference)> beforeRemove)
    {
        g_beforeRemove = std::move(beforeRemove);
    }

    /**
     * The game's data is loaded, so the NPCs can be read from now.
     */
    void setGameDataLoaded()
    {
        g_gameDataLoaded = true;
    }

    /**
     * The NPC records of the load order, read on a worker from the first ask once the game's data is loaded, with the
     * Common NPCs; its options set from the config at each ask, so a change shows on the next. Null before the data is
     * loaded, and while the worker reads them unless the ask waits. Game thread only.
     */
    NpcIndex* npcIndex(const Await await)
    {
        const auto index = g_gameDataLoaded ? g_npcs.get(await) : nullptr;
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
        if (const auto index = g_gameDataLoaded ? g_npcs.get(Await::No) : nullptr) {
            readCommonGroups(*index);
        }
    }

    /**
     * A save was loaded: the actors spawned before are the game's own now, so the mod forgets them (the session
     * tracker empties the registry).
     */
    void onSessionLoaded()
    {
        g_handles.clear();
        g_pendingFoes.clear();
    }

    /**
     * Every frame: a foe whose AI process is up starts combat with the player; one gone, or waiting too long, is let be.
     */
    void onFrameUpdate()
    {
        const auto player = loadedPlayer();
        if (!player) {
            return;
        }
        if (g_spawns && !g_handles.empty()) {
            const auto worn = wornFrameId();
            const auto gone = [worn](const std::uint32_t formId) {
                return spawnGone(formId, worn);
            };
            g_spawns->forgetGone(gone);
            std::erase_if(g_handles, [&gone](const auto& entry) {
                return gone(entry.first);
            });
        }
        if (g_pendingFoes.empty()) {
            return;
        }
        std::erase_if(g_pendingFoes, [&](PendingFoe& foe) {
            const auto reference = foe.handle.get();
            const auto actor = reference ? reference->As<RE::Actor>() : nullptr;
            if (!actor || actor->IsDeleted() || actor->IsDisabled()) {
                return true;
            }
            if (actor->currentProcess && actor->currentProcess->high) {
                f4cf::game::startCombat(actor, player);
                logger::info("Spawn: foe {:08X} attacks the player", actor->formID);
                return true;
            }
            if (--foe.framesLeft <= 0) {
                logger::warn("Spawn: foe {:08X} got no AI process, no combat started", actor->formID);
                return true;
            }
            return false;
        });
    }

    /**
     * The NPCs for devbench's `npcs`: those of a source (common, all or a plugin) and a type that `query` finds,
     * every record whatever the page lists, at most `limit`, each with its plugin and local form ID, type, flags, race,
     * how many records share its name and whether the page lists it; with `keywords`, its race's keywords; with the
     * sources, their counts as the page lists them, and the Common NPCs' groups.
     */
    json readNpcs(const json& args)
    {
        const auto index = npcIndex(Await::Yes);
        if (!index) {
            return { { "loaded", false } };
        }
        if (const auto form = tool::textArg(args, "form", ""); !form.empty()) {
            return recordJson(static_cast<std::uint32_t>(std::stoul(form, nullptr, 16)));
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
        const auto limit = tool::limitArg(args, MAX_LIMIT);
        const bool withKeywords = tool::flagArg(args, "keywords");

        const auto& entries = index->entries();
        std::size_t names = 0;
        std::size_t shared = 0;
        for (std::size_t place = 0; place < entries.size(); ++place) {
            names += index->isFirstOfName(place) ? 1 : 0;
            shared += index->sameNameCount(place) > 1 ? 1 : 0;
        }
        const bool oneOfEachName = index->options().oneOfEachName;
        const auto found = index->find(*source, type, query, true);
        auto npcs = json::array();
        for (const auto place : found) {
            if (npcs.size() >= limit) {
                break;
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
                { "race", race ? items::gameTextToUtf8(RE::TESFullName::GetFullName(*race, false)) : std::string() } };
            if (withKeywords && race) {
                item["raceKeywords"] = keywordIds(*race);
            }
            npcs.push_back(std::move(item));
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
            { "total", found.size() },
            { "npcs", std::move(npcs) } };
    }

    /**
     * A spawn's references as the game has them now, for the front page's help line: how many actors are dead (dying or
     * dead), how many in combat, how far the nearest is, in meters (a game unit is 1.428 cm), and whether the player is
     * in a frame of it, which has no distance of its own then.
     */
    cheats_tools::actors::SpawnStates spawnStates(const cheats_tools::actors::Spawn& spawn)
    {
        constexpr float METERS_PER_UNIT = 0.01428f;
        cheats_tools::actors::SpawnStates states;
        const auto player = loadedPlayer();
        if (!player) {
            return states;
        }
        const auto worn = wornFrameId();
        for (const auto formId : spawn.references) {
            const auto reference = spawnedReference(formId);
            if (!reference) {
                continue;
            }
            if (formId == worn) {
                states.worn = true;
                continue;
            }
            if (const auto actor = reference->As<RE::Actor>()) {
                if (const auto life = actor->GetLifeState(); life == RE::LIFE_STATE::kDying || life == RE::LIFE_STATE::kDead) {
                    ++states.dead;
                } else if (actor->IsInActiveCombat()) {
                    ++states.inCombat;
                }
            }
            const float meters = reference->GetPosition().GetDistance(player->GetPosition()) * METERS_PER_UNIT;
            states.nearestMeters = states.nearestMeters ? (std::min)(*states.nearestMeters, meters) : meters;
        }
        return states;
    }

    /**
     * The spawns of the session for devbench's `spawned`: each its number, kind, record, count asked, disposition, when
     * and where, and its references as the game has them now: disabled, deleted, worn (the frame the player is in),
     * distance and position; an actor's dead (life state), hostile to the player, Aggression, in combat, and faction
     * ranks. With the frame the player is in, read as the registry reads it.
     */
    json readSpawned()
    {
        const auto player = loadedPlayer();
        if (!player) {
            return { { "loaded", false } };
        }
        const auto aggression = RE::ActorValue::GetSingleton()->aggression;
        const auto worn = wornFrameId();
        auto spawns = json::array();
        for (const auto& spawn : g_spawns->spawns()) {
            auto actors = json::array();
            for (const auto formId : spawn.references) {
                json entry{ { "reference", std::format("0x{:08X}", formId) } };
                const auto reference = spawnedReference(formId);
                if (!reference) {
                    entry["gone"] = true;
                    actors.push_back(std::move(entry));
                    continue;
                }
                const auto base = reference->GetObjectReference();
                entry["base"] = base ? std::format("0x{:08X}", base->formID) : std::string();
                entry["name"] = base ? items::gameTextToUtf8(RE::TESFullName::GetFullName(*base, false)) : std::string();
                entry["disabled"] = reference->IsDisabled();
                entry["deleted"] = reference->IsDeleted();
                entry["worn"] = formId == worn;
                entry["distance"] = reference->GetPosition().GetDistance(player->GetPosition());
                entry["position"] = { reference->GetPosition().x, reference->GetPosition().y, reference->GetPosition().z };
                const auto actor = reference->As<RE::Actor>();
                if (!actor) {
                    actors.push_back(std::move(entry));
                    continue;
                }
                entry["lifeState"] = std::to_underlying(actor->GetLifeState());
                entry["hostileToPlayer"] = actor->GetHostileToActor(player);
                entry["aggression"] = aggression ? actor->GetActorValue(*aggression) : -1.0f;
                entry["inCombat"] = actor->IsInActiveCombat();
                entry["hasHighProcess"] = actor->currentProcess && actor->currentProcess->high;
                entry["factions"] = factionsJson(*actor);
                actors.push_back(std::move(entry));
            }
            spawns.push_back({ { "spawn", spawn.number },
                { "kind",
                    spawn.kind == SpawnKind::PowerArmor  ? "powerArmor"
                    : spawn.kind == SpawnKind::Settler   ? "settler"
                    : spawn.kind == SpawnKind::Workbench ? "workbench"
                                                         : "npc" },
                { "name", spawn.name },
                { "plugin", spawn.plugin },
                { "localId", std::format("0x{:X}", spawn.localId) },
                { "count", spawn.count },
                { "left", spawn.references.size() },
                { "as", cheats_tools::actors::dispositionId(spawn.disposition) },
                { "when", spawn.when },
                { "where", spawn.where },
                { "actors", std::move(actors) } });
        }
        return { { "loaded", true },
            { "spawns", std::move(spawns) },
            { "actors", g_spawns->referenceCount() },
            { "pendingFoes", g_pendingFoes.size() },
            { "wornFrame", worn ? json(std::format("0x{:08X}", worn)) : json(nullptr) } };
    }
}
