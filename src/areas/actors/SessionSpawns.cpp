#include "SessionSpawns.h"

#include <algorithm>
#include <format>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "core/common/Texts.h"
#include "core/game/Factions.h"
#include "core/game/Forms.h"
#include "core/game/GameUtils.h"
#include "core/game/Hostility.h"
#include "core/game/NpcTemplates.h"
#include "core/game/Places.h"
#include "core/game/Placing.h"
#include "core/game/PlayerNodes.h"
#include "core/game/PowerArmor.h"
#include "times/SavedTime.h"
#include "tool/QueryArgs.h"

using cheats_tools::actors::Spawn;
using cheats_tools::actors::SpawnKind;
using json = nlohmann::json;
using f4cf::game::getLoadedPlayer;

namespace
{
    using namespace cheats_tools::actions;
    using cheats_tools::areas::actors::BeforeRemove;

    // the session's spawns, the session tracker's, set at load
    cheats_tools::actors::SpawnRegistry* g_spawns = nullptr;
    // a handle for each reference the registry holds, by its form ID: a runtime form ID is given again once its
    // reference is deleted, so the handle tells whether the form ID still names the reference spawned
    std::unordered_map<std::uint32_t, RE::ObjectRefHandle> g_handles;
    // the spawned references the player disabled on Target » Actions, still the mod's to enable and remove
    std::unordered_set<std::uint32_t> g_disabledByPlayer;
    // the step of the area that placed a spawn before each of its references is removed, by the spawn's number
    std::unordered_map<int, BeforeRemove> g_beforeRemove;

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
     * The form ID of the power armor frame the player is in, 0 for none.
     */
    std::uint32_t wornFrameId()
    {
        const auto player = getLoadedPlayer();
        const auto frame = player ? f4cf::game::getWornPowerArmorFrame(*player) : nullptr;
        return frame ? frame->formID : 0;
    }

    /**
     * Whether a spawned reference is gone for the registry: no longer there, deleted, or disabled by other means (the
     * console's disable, a script), as Remove disables it and drops it at once. One disabled on Target » Actions stays,
     * and so does the frame the player is in (`worn`), whatever entering it did to its reference.
     */
    bool spawnGone(const std::uint32_t formId, const std::uint32_t worn)
    {
        const auto reference = spawnedReference(formId);
        return !reference || reference->IsDeleted() || (reference->IsDisabled() && formId != worn && !g_disabledByPlayer.contains(formId));
    }

    /**
     * Whether a spawn has the power armor frame the player is in (`worn`, 0 for none), which stays until they are out.
     */
    bool holdsWorn(const Spawn& spawn, const std::uint32_t worn)
    {
        return worn != 0 && std::ranges::contains(spawn.references, worn);
    }

    /**
     * Removes references of a spawn (deleteReference), each after its area's own step; one already gone is skipped.
     * Answers how many were removed.
     */
    int removeReferences(const int spawn, const std::vector<std::uint32_t>& formIds)
    {
        const auto step = g_beforeRemove.find(spawn);
        int removed = 0;
        for (const auto formId : formIds) {
            const auto reference = spawnedReference(formId);
            g_handles.erase(formId);
            g_disabledByPlayer.erase(formId);
            if (!reference || reference->IsDeleted()) {
                continue;
            }
            if (step != g_beforeRemove.end()) {
                step->second(*reference);
            }
            f4cf::game::deleteReference(*reference);
            ++removed;
        }
        return removed;
    }

    /**
     * Removes a whole spawn, out of the registry too. Answers how many of its references were removed.
     */
    int removeWhole(const int number)
    {
        const auto references = g_spawns->remove(number);
        const auto removed = references ? removeReferences(number, *references) : 0;
        g_beforeRemove.erase(number);
        return removed;
    }

    /**
     * What Remove spawned took away, by what it was, and whether the frame the player is in was kept.
     */
    struct Removed
    {
        int actors = 0;
        int frames = 0;
        int benches = 0;
        int objects = 0;
        bool keptWorn = false;

        int& of(const SpawnKind kind)
        {
            switch (kind) {
            case SpawnKind::PowerArmor:
                return frames;
            case SpawnKind::Workbench:
                return benches;
            case SpawnKind::Object:
                return objects;
            case SpawnKind::Npc:
            case SpawnKind::Settler:
                break;
            }
            return actors;
        }
    };

    /**
     * The result of a removal: a sentence for each kind of thing removed, one for none, and where the frame the player is
     * in was kept, that it stays.
     */
    ActionResult removedResult(const Removed& removed)
    {
        std::string message;
        const auto say = [&message](const std::string& sentence) {
            message += (message.empty() ? "" : " ") + sentence;
        };
        const auto count = [&say](const std::string& key, const int number) {
            if (number > 0) {
                say(common::pluralText(key, number, number));
            }
        };
        count("actors.removeSpawned.done", removed.actors);
        count("actors.removeSpawned.frames", removed.frames);
        count("actors.removeSpawned.benches", removed.benches);
        count("actors.removeSpawned.objects", removed.objects);
        if (message.empty()) {
            say(common::text("actors.removeSpawned.none"));
        }
        if (removed.keptWorn) {
            say(common::text("actors.removeSpawned.wornKept"));
        }
        auto result = ActionResult::done(message);
        result.data = { { "removed", removed.actors + removed.frames + removed.benches + removed.objects },
            { "frames", removed.frames },
            { "benches", removed.benches },
            { "objects", removed.objects },
            { "keptWorn", removed.keptWorn } };
        return result;
    }

    /**
     * Removes one spawn of the session, by its number: each of its references still there. Refused for a number not
     * listed, as one already removed or gone, and for the frame the player is in.
     */
    ActionResult removeSpawn(const Params& params)
    {
        if (!getLoadedPlayer()) {
            return ActionResult::refused(common::text("actors.spawn.noGame"));
        }
        const auto number = params.getInt("spawn");
        const auto spawn = g_spawns->find(number);
        if (!spawn) {
            return ActionResult::refused(common::formatText("actors.removeSpawn.notFound", number));
        }
        if (holdsWorn(*spawn, wornFrameId())) {
            return ActionResult::refused(common::text("actors.removeSpawn.worn"));
        }
        const auto name = spawn->name;
        const auto kind = spawn->kind;
        const auto removed = removeWhole(number);
        logger::info("Spawn {}: {} x {} removed", number, removed, name);
        // a thing has a name of its own, where actors are counted
        if ((kind == SpawnKind::PowerArmor || kind == SpawnKind::Workbench || kind == SpawnKind::Object) && removed > 0) {
            auto result = ActionResult::done(common::formatText("actors.removeSpawn.frameDone", name));
            result.data = { { "removed", removed }, { "frames", kind == SpawnKind::PowerArmor ? removed : 0 }, { "keptWorn", false } };
            return result;
        }
        return removedResult({ .actors = removed });
    }

    /**
     * Removes every spawn of the session, and nothing the mod did not spawn, but the power armor frame the player is in,
     * which stays listed.
     */
    ActionResult removeSpawned(const Params&)
    {
        if (!getLoadedPlayer()) {
            return ActionResult::refused(common::text("actors.spawn.noGame"));
        }
        const auto worn = wornFrameId();
        Removed removed;
        // a copy, as each is taken out of the registry
        for (const auto spawns = g_spawns->spawns(); const auto& spawn : spawns) {
            if (holdsWorn(spawn, worn)) {
                removed.keptWorn = true;
            } else {
                removed.of(spawn.kind) += removeWhole(spawn.number);
            }
        }
        logger::info("Spawn: {} spawned actors, {} power armor frames, {} workbenches and {} objects removed{}",
            removed.actors,
            removed.frames,
            removed.benches,
            removed.objects,
            removed.keptWorn ? ", the worn frame kept" : "");
        return removedResult(removed);
    }

    /**
     * An actor's faction ranks as the game reads them for devbench: each faction its record gives it, PlayerFaction
     * and RaiderFaction, with the actor's rank, negative for not a member.
     */
    json factionsJson(RE::Actor& actor)
    {
        const auto record = actor.GetObjectReference();
        auto factions = record ? f4cf::game::getNpcFactions(*record) : std::vector<RE::TESFaction*>();
        for (const auto id : { f4cf::game::PLAYER_FACTION_FORM_ID, f4cf::game::RAIDER_FACTION_FORM_ID }) {
            const auto faction = RE::TESForm::GetFormByID<RE::TESFaction>(id);
            if (faction && std::ranges::find(factions, faction) == factions.end()) {
                factions.push_back(faction);
            }
        }
        auto answer = json::array();
        for (const auto faction : factions) {
            answer.push_back(
                { { "faction", std::format("0x{:08X}", faction->formID) }, { "name", f4cf::game::getFormName(*faction) }, { "rank", actor.GetFactionRank(faction, false) } });
        }
        return answer;
    }
}

namespace cheats_tools::areas::actors
{
    /**
     * Registers the two actions that take away what the mod placed, each persistent. The spawns are kept in `spawns`, the
     * session tracker's.
     */
    void registerSpawnedActions(ActionRegistry& registry, cheats_tools::actors::SpawnRegistry& spawns)
    {
        g_spawns = &spawns;
        registry.add(
            { .id = REMOVE_SPAWN, .actionClass = ActionClass::Persistent, .params = { { .name = "spawn", .type = ParamType::Int } }, .run = removeSpawn, .favorite = false });
        registry.add({ .id = REMOVE_SPAWNED, .actionClass = ActionClass::Persistent, .run = removeSpawned, .favorite = false });
    }

    /**
     * Keeps references an area placed as a spawn of the session: each reference still there, with a handle so a form ID
     * given again is not taken for it, and when and where the player is now. `beforeRemove` is run on each before it is
     * removed. Answers its number, 0 where nothing is kept (no reference left).
     */
    int keepSpawn(Spawn spawn, const std::vector<RE::ObjectRefHandle>& placed, BeforeRemove beforeRemove)
    {
        const auto player = getLoadedPlayer();
        if (!g_spawns || !player) {
            return 0;
        }
        for (const auto& handle : placed) {
            if (const auto reference = handle.get()) {
                g_handles.insert_or_assign(reference->formID, handle);
                spawn.references.push_back(reference->formID);
            }
        }
        spawn.when = cheats_tools::times::clockText(cheats_tools::times::timeNow());
        spawn.where = f4cf::game::getPlaceName(*player);
        const auto count = spawn.references.size();
        const auto name = spawn.name;
        const auto number = g_spawns->add(std::move(spawn));
        if (number != 0 && beforeRemove) {
            g_beforeRemove.emplace(number, std::move(beforeRemove));
        }
        logger::info("Spawn {}: {} x {} placed", number, count, name);
        return number;
    }

    /**
     * Whether a form ID names a reference the mod placed in this session, which is still there.
     */
    bool isSpawned(const std::uint32_t formId)
    {
        return g_spawns && g_spawns->holding(formId) && spawnedReference(formId);
    }

    /**
     * Removes one reference the mod spawned, as Remove does a whole spawn: out of its spawn, which is gone itself with the
     * last. False where the mod spawned none of that form ID in this session.
     */
    bool removeSpawnedReference(const std::uint32_t formId)
    {
        if (!isSpawned(formId)) {
            return false;
        }
        const auto number = g_spawns->holding(formId)->number;
        const bool removed = removeReferences(number, { formId }) == 1;
        g_spawns->drop(formId);
        if (!g_spawns->find(number)) {
            g_beforeRemove.erase(number);
        }
        return removed;
    }

    /**
     * Keeps a reference the mod spawned in its spawn while the player has it disabled, until it is enabled again; one the
     * mod did not spawn is let be.
     */
    void setSpawnDisabled(const std::uint32_t formId, const bool disabled)
    {
        if (disabled && spawnedReference(formId)) {
            g_disabledByPlayer.insert(formId);
        } else {
            g_disabledByPlayer.erase(formId);
        }
    }

    /**
     * Every frame: the references that are gone leave their spawns (spawnGone), and a spawn left with none the session.
     */
    void forgetGoneSpawns()
    {
        if (!g_spawns || g_handles.empty()) {
            return;
        }
        const auto worn = wornFrameId();
        const auto gone = [worn](const std::uint32_t formId) {
            return spawnGone(formId, worn);
        };
        if (!g_spawns->forgetGone(gone)) {
            return;
        }
        std::erase_if(g_handles, [&gone](const auto& entry) {
            return gone(entry.first);
        });
        std::erase_if(g_disabledByPlayer, [](const std::uint32_t formId) {
            return !g_handles.contains(formId);
        });
        std::erase_if(g_beforeRemove, [](const auto& entry) {
            return !g_spawns->find(entry.first);
        });
    }

    /**
     * A save was loaded: what was spawned before is the game's own now, so the mod forgets it (the session tracker empties
     * the registry).
     */
    void onSpawnsSessionLoaded()
    {
        g_handles.clear();
        g_disabledByPlayer.clear();
        g_beforeRemove.clear();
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
        const auto player = getLoadedPlayer();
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
                if (f4cf::game::isDead(*actor)) {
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
        const auto player = getLoadedPlayer();
        if (!player) {
            return tool::notLoaded();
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
                entry["name"] = base ? f4cf::game::getFormName(*base) : std::string();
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
                    : spawn.kind == SpawnKind::Object    ? "object"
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
            { "wornFrame", worn ? json(std::format("0x{:08X}", worn)) : json(nullptr) } };
    }
}
