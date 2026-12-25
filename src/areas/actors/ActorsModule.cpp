#include "ActorsModule.h"

#include "ActorActions.h"
#include "CommonNpcs.h"
#include "CompanionActions.h"
#include "CompanionsFile.h"
#include "Config.h"
#include "VendorActions.h"
#include "areas/target/TargetActions.h"
#include "areas/target/TargetBar.h"
#include "tool/DevBenchTool.h"

namespace cheats_tools::areas::actors
{
    /**
     * Registers the area's actions, makes its pages' views over the game, and gives the front page its Spawned this
     * session.
     */
    ActorsModule::ActorsModule(const ModuleContext& context)
        : AreaModule(context)
    {
        registerActorActions(context.registry, modFolder() / COMMON_NPCS_FILE, context.tracker.spawns());
        registerCompanionActions(context.registry, modFolder() / COMPANIONS_FILE, context.tracker.holds());
        _companionsView = std::make_shared<CompanionsView>(CompanionsHost{ .withYou = withYouText,
            .yourCompanion = yourCompanion,
            .onTarget = actsOnTarget,
            .setOnTarget = setActsOnTarget,
            .targetBar = std::make_shared<target::TargetBar>(target::TargetBarHost{ .target = target::readTarget,
                .run =
                    [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                        _context.panel.runRow(actionId, params, std::move(onResult));
                    },
                .openNearby =
                    [this] {
                        _context.panel.openPageById("target", "nearby");
                    } }),
            .cheatOn = companionCheatOn,
            .companions = companionList,
            .reload = reloadCompanions,
            .run = [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                _context.panel.runRow(actionId, params, std::move(onResult));
            } });
        setVendorsFile(modFolder() / VENDORS_FILE);
        _vendorsView = std::make_shared<VendorsView>(VendorsHost{ .vendors = vendorList,
            .reload = reloadVendors,
            .run = [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                _context.panel.runRow(actionId, params, std::move(onResult));
            } });
        _spawnView = std::make_shared<NpcSpawnView>(NpcSpawnHost{ .index = []() -> const cheats_tools::actors::NpcIndex* {
                                                                     return npcIndex(common::Await::No);
                                                                 },
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                },
            // a session override of the config's [Actors] key, as the item browser's options
            .setOneOfEachName =
                [](const bool on) {
                    const auto owner = std::string(Version::PROJECT);
                    g_config.clearConfigOverride(owner, "Actors", "bOneNpcOfEachName");
                    if (g_config.oneNpcOfEachName == on) {
                        return;
                    }
                    if (const auto set = g_config.setConfigOverride(owner, "Actors", "bOneNpcOfEachName", on); !set) {
                        logger::warn("Actors: One NPC of each name was not set: {}", set.error());
                    }
                },
            .reloadCommon =
                [] {
                    reloadCommonNpcs();
                } });
        _spawnedView = std::make_shared<SpawnedView>(SpawnedHost{ .spawns = [&spawns = context.tracker.spawns()]() -> const std::vector<cheats_tools::actors::Spawn>& {
                                                                     return spawns.spawns();
                                                                 },
            .states = spawnStates,
            .run =
                [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
                    _context.panel.runRow(actionId, params, std::move(onResult));
                } });
        context.panel.addFrontPageView(_spawnedView);
    }

    /**
     * Actors: Spawn, Companions and Vendors, their views.
     */
    ui::Area ActorsModule::panelArea() const
    {
        return { .id = "actors",
            .pages = { { .id = "spawn", .view = _spawnView },
                { .id = "companions", .view = _companionsView, .viewActions = { COMPANION_CHEATS.begin(), COMPANION_CHEATS.end() } },
                { .id = "vendors", .view = _vendorsView } } };
    }

    /**
     * The actors queries: the NPC records, and the spawns of the session.
     */
    void ActorsModule::addQueries(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "npcs",
            .summary = "npcs finds the load order's NPCs, spawned with run actors.spawn",
            .description =
                "the load order's NPC records (read on the first call), every one, in name order: those of a source and a type that a "
                "query finds. Answers records, names (how many names they have), sharedName (how many records share a name with "
                "another), total (how many match) and npcs, each its name, plugin and localId (the form actors.spawn takes), formId, type "
                "(humans, ghouls, superMutants, synths, robots, creatures, other), unique, leveled, preset (flagged a face preset), sameName (how many records have its name) "
                "and race",
            .arguments = { { "query",
                               { { "type", "string" },
                                   { "description",
                                       "npcs: words that each start a word of the name, or a form ID (four to eight hex digits, in this load order or within its plugin); none "
                                       "lists every NPC" } } },
                { "source", { { "type", "string" }, { "description", "npcs: all (the default), or a plugin's file name" } } },
                { "type", { { "type", "string" }, { "description", "npcs: all (the default), or a type: humans, ghouls, superMutants, synths, robots, creatures, other" } } },
                { "limit", { { "type", "integer" }, { "description", "npcs: the most to list, 50 by default, up to 1000" } } },
                { "keywords", { { "type", "boolean" }, { "description", "npcs: true adds each race's keywords' editor IDs (raceKeywords)" } } },
                { "form",
                    { { "type", "string" },
                        { "description",
                            "npcs: a record's form ID in hex (00002F1E) instead: that record as the game has it, listed or not: name and storedName, flags, "
                            "templateUseFlags, template and its type, preset, unique, leveled, race" } } } },
            .handler = [](const nlohmann::json& args) {
                return readNpcs(args);
            } });
        tool.addQuery({ .name = "spawned",
            .summary = "spawned lists the spawns of this session, one removed with run actors.removeSpawn, all with run actors.removeSpawned",
            .description = "the spawns of this session, the front page's list, in order: each its spawn (the number actors.removeSpawn takes), "
                           "kind (npc, or powerArmor: a frame items.placePowerArmor placed), name, plugin and localId, count (asked), left (still there), "
                           "as, when and where, and actors, each its reference and as the game has it now: base, name, disabled, deleted, worn (the frame "
                           "the player is in), distance and position, and an actor's lifeState (0 alive), aggression, inCombat, hostileToPlayer, "
                           "hasHighProcess, factions (each faction its record gives it, PlayerFaction and RaiderFaction, with its rank, negative for not "
                           "a member); gone for one no longer there. actors: how many references are left in all; pendingFoes: foes waiting for their AI "
                           "to attack; wornFrame: the power armor frame the player is in, null for none",
            .handler = [](const nlohmann::json&) {
                return readSpawned();
            } });
        tool.addQuery({ .name = "companions",
            .summary = "companions reads the companion with the player and the Companions and Vendors lists, brought with run actor.bring, gone to with run actor.goTo and made "
                       "friendly with run companion.makeFriendly",
            .description = "the companion with the player as each route finds it: route (followers: the Followers quest's Companion and DogmeatCompanion "
                           "aliases; teammates: the player's teammates among the actors processed; none), companion, dogmeat and teammates, each its "
                           "formId, name, teammate, lifeState, disabled, hostileToPlayer, inCombat, crimeFaction (formId, name, playerEnemy), affinity (CA_Affinity), wantsToTalk "
                           "(CA_WantsToTalk), meters, keywords "
                           "(dontUseAmmo, preventArmorDamage) and carryWeight; withYou (as the page says it); held, each companion cheat on and its "
                           "actor, name and whether the mod changed the actor (applied); saving; and companions, each entry of Companions.toml of a "
                           "loaded plugin, its name, plugin, localId (the form actor.bring, actor.goTo and companion.makeFriendly take as actor), inMemory, withYou, why (why "
                           "Bring and Go cannot run) and actor; notLoaded (entries of plugins not loaded) and error; vendors: each entry of "
                           "Vendors.toml of a loaded plugin, its name, section, plugin, localId, inMemory (its reference, which Bring needs), hasPlace and "
                           "place (where Go goes while it is not in memory) and why, with notLoaded and error",
            .handler = [](const nlohmann::json&) {
                return readCompanionsQuery();
            } });
    }

    /**
     * The NPC records may be read from now on.
     */
    void ActorsModule::onGameDataLoaded()
    {
        setGameDataLoaded();
    }

    /**
     * Starts reading the NPC records on a worker, so the search finds them.
     */
    void ActorsModule::onSearchStarted()
    {
        npcIndex(common::Await::No);
    }

    /**
     * The actors spawned before are the game's own now, so they are forgotten.
     */
    void ActorsModule::onSessionLoaded()
    {
        actors::onSessionLoaded();
        onCompanionsSessionLoaded();
    }

    /**
     * A foe starts combat with the player once its AI is up.
     */
    void ActorsModule::onFrameUpdate()
    {
        actors::onFrameUpdate();
    }

}
