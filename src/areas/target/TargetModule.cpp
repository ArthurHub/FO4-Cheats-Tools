#include "TargetModule.h"

#include "ActorStateActions.h"
#include "ActorTargetActions.h"
#include "FactionActions.h"
#include "IdleActions.h"
#include "Inspector.h"
#include "InventoryActions.h"
#include "PickedActor.h"
#include "ReferenceTargetActions.h"
#include "TargetActions.h"
#include "areas/ActorValueEdits.h"
#include "areas/conditions/ConditionsPageView.h"
#include "areas/effects/EffectActions.h"
#include "areas/pointing/Aiming.h"
#include "core/common/Texts.h"
#include "tool/DevBenchTool.h"

namespace
{
    using cheats_tools::areas::target::Needs;
    using cheats_tools::areas::target::pickedActor;
    using cheats_tools::areas::target::whyNotActor;

    // persistent, each on the picked actor: an actor value set, and put back to what it was before its first change in the session
    constexpr auto SET_ACTOR_VALUE = "target.setActorValue";
    constexpr auto RESET_ACTOR_VALUE = "target.resetActorValue";
    // persistent, each on the picked actor: an effect on it ended, a spell given or taken away, and one cast
    constexpr auto END_EFFECT = "target.endEffect";
    constexpr auto SET_SPELL = "target.setSpell";
    constexpr auto CAST_SPELL = "target.castSpell";

    std::string whyNoActor()
    {
        return whyNotActor(Needs::Actor);
    }

    std::uint32_t pickedActorId()
    {
        const auto actor = pickedActor();
        return actor ? actor->GetFormID() : 0;
    }

    /**
     * The picked actor, as whose actor values the page edits.
     */
    const cheats_tools::areas::actor_values::Whose& ofPick()
    {
        static const cheats_tools::areas::actor_values::Whose whose{ .setAction = SET_ACTOR_VALUE, .resetAction = RESET_ACTOR_VALUE, .actor = pickedActor, .whyNone = whyNoActor };
        return whose;
    }

    /**
     * The picked actor, whose effects and spells Target » Effects is of; its spells act on it only while it is loaded.
     */
    const cheats_tools::areas::effects::Whose& effectsOfPick()
    {
        static const cheats_tools::areas::effects::Whose whose{ .endEffect = END_EFFECT,
            .setSpell = SET_SPELL,
            .castSpell = CAST_SPELL,
            .actor =
                [] {
                    return whyNotActor(Needs::Alive).empty() ? pickedActor() : nullptr;
                },
            .whyNone =
                [] {
                    return whyNotActor(Needs::Alive);
                } };
        return whose;
    }
}

namespace cheats_tools::areas::target
{
    /**
     * Registers the target's actions, and makes Nearby's view and the pages' target bars over the game.
     */
    TargetModule::TargetModule(const ModuleContext& context)
        : AreaModule(context)
    {
        registerTargetActions(context.registry, context.tracker.spawns());
        registerActorTargetActions(context.registry);
        registerReferenceTargetActions(context.registry);
        registerActorStateActions(context.registry, context.tracker.holds(), [this](const conditions::Owner& owner, const std::string& name) {
            _context.panel.openChild(std::make_shared<conditions::ConditionsPageView>(conditions::readOwnerConditions, owner), common::formatText("target.packageOf", name));
        });
        registerFactionActions(context.registry);
        registerInventoryActions(context.registry);
        registerIdleActions(context.registry);
        actor_values::registerActorValueActions(context.registry, ofPick());
        effects::registerEffectActions(context.registry, effectsOfPick());
        const ui::RowRunner run = [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
            _context.panel.runRow(actionId, params, std::move(onResult));
        };
        // a change of a value tells nothing when done: its row shows it
        const ui::RowRunner runValue = [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
            _context.panel.runValue(actionId, params, std::move(onResult));
        };
        _nearbyBar = std::make_shared<TargetBar>(TargetBarHost{ .target = readTarget, .run = run });
        _targetBar = std::make_shared<TargetBar>(TargetBarHost{ .target = readTarget, .run = run, .openNearby = [this] {
                                                                   _context.panel.openPageById("target", "nearby");
                                                               } });
        _inspectView = std::make_shared<InspectView>(
            inspectTarget,
            [] {
                const auto reference = pickedReference();
                return reference ? reference->GetFormID() : 0u;
            },
            [](std::uint32_t) {
                return readTargetScripts();
            });
        _nearbyView = std::make_shared<NearbyView>(NearbyHost{ .picked =
                                                                   [] {
                                                                       const auto reference = pickedReference();
                                                                       return reference ? reference->formID : 0u;
                                                                   },
            .scan = scanNearby,
            .unseenToo = pointing::unseenToo,
            .setUnseenToo = pointing::setUnseenToo,
            .run = run });
        _factionsView = std::make_shared<FactionsView>(factionsHost(runValue));
        _inventoryView = std::make_shared<InventoryView>(inventoryHost(run));
        _effectsView =
            std::make_shared<effects::EffectsView>(effects::effectsHost(effectsOfPick(), run, [this](const cheats_tools::effects::ActiveEffect& effect, RE::Actor& actor) {
                effects::openEffectConditions(_context.panel, effect, actor);
            }));
        _idlesView = std::make_shared<playback::PlaybackView>(idlesPage(), idlesHost(run, [this](const conditions::Owner& owner, const std::string& name) {
            _context.panel.openChild(std::make_shared<conditions::ConditionsPageView>(conditions::readOwnerConditions, owner), name);
        }));
        _valuesView = std::make_shared<PickedValuesView>(std::make_shared<ValuesView>(actor_values::actorValuesPage(ofPick()), actor_values::actorValuesHost(ofPick(), runValue)),
            pickedActorId,
            whyNoActor);
    }

    /**
     * Target: Nearby, then what is done to the pick: Actions; Actor, what an actor does; its Factions; Inventory, what the
     * pick carries; an actor's Effects, Animations and Actor values; and Inspect, what the game has of it.
     */
    ui::Area TargetModule::panelArea() const
    {
        return { .id = "target",
            .pages = { { .id = "nearby", .view = _nearbyView, .pinned = _nearbyBar },
                { .id = "actions",
                    .rows = { { .actionId = GO_TO, .section = "any" },
                        { .actionId = ACTIVATE, .section = "any" },
                        { .actionId = SELECT_IN_CONSOLE, .section = "any" },
                        ui::PageRow{ .actionId = ENABLED, .section = "any" },
                        { .actionId = DELETE_REFERENCE, .section = "any" },
                        { .actionId = HEAL, .section = "actor" },
                        { .actionId = DAMAGE, .section = "actor", .stops = { 10, 25, 50, 100, 250, 1000 }, .note = healthNote },
                        { .actionId = KILL, .section = "actor" },
                        { .actionId = RESURRECT, .section = "actor" },
                        ui::PageRow{ .actionId = ESSENTIAL, .section = "actor" },
                        ui::PageRow{ .actionId = INVULNERABLE, .section = "actor" },
                        { .actionId = UNLOCK, .section = "thing" },
                        ui::PageRow{ .actionId = LOCK, .section = "thing" },
                        ui::PageRow{ .actionId = OWNER, .section = "thing" } },
                    .foldingSections = true,
                    .openAtFirst = { "any", "actor", "thing" },
                    .pinned = _targetBar },
                { .id = "actor",
                    .rows = { { .actionId = BRING, .section = "withYou" },
                        ui::PageRow{ .actionId = TEAMMATE, .section = "withYou" },
                        { .actionId = ATTACK_YOU, .section = "withYou" },
                        { .actionId = CALM, .section = "withYou" },
                        ui::PageRow{ .actionId = NO_AI, .section = "behavior" },
                        { .actionId = CHOOSE_PACKAGE, .section = "behavior" },
                        { .actionId = PACKAGE_CONDITIONS, .section = "behavior" },
                        ui::PageRow{ .actionId = AGGRESSION, .section = "behavior" },
                        ui::PageRow{ .actionId = CONFIDENCE, .section = "behavior" },
                        ui::PageRow{ .actionId = ASSISTANCE, .section = "behavior" },
                        ui::PageRow{ .actionId = SIZE, .section = "looks" } },
                    .foldingSections = true,
                    .openAtFirst = { "withYou", "behavior", "looks" },
                    .pinned = _targetBar },
                { .id = "factions", .view = _factionsView, .pinned = _targetBar },
                { .id = "inventory", .view = _inventoryView, .pinned = _targetBar },
                { .id = "effects", .view = _effectsView, .pinned = _targetBar },
                { .id = "animations", .view = _idlesView, .pinned = _targetBar },
                { .id = "actorValues", .view = _valuesView, .pinned = _targetBar },
                { .id = "inspect", .view = _inspectView, .pinned = _targetBar } } };
    }

    /**
     * The target query: the pick, and the references near the player; and the pointing query.
     */
    void TargetModule::addQueries(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "target",
            .summary = "target reads the picked reference, picked with run target.pick, and with nearby the references near the player",
            .description = "picked: the reference the target's actions act on, null for none: its formId, base, recordType, name, plugin, actor, spawned (by this "
                           "mod in this session), disabled, loaded, meters, position, care (none, questCritical or persistent) and what decides it: essential, "
                           "questObject and persistent; of an actor dead, health, maxHealth and invulnerable, of a thing locked, lockLevel, owner (the "
                           "form ID of its own owner) and ownerByPlace (its own or its place's). With inspect true, inspect: what Inspect shows, a list "
                           "a section (reference, base) of its lines, each its id, value and note. With scripts true, scripts: each script attached to the pick, its name, state, "
                           "variables and properties. With nearby true, nearby: all (how many references are within 50 m), total (how "
                           "many pass), scanMs and "
                           "references, nearest first, each its formId (which target.pick takes), base, recordType, kind, name, meters and disabled",
            .arguments = { { "inspect", { { "type", "boolean" }, { "description", "target: true gives what Inspect shows of the pick too" } } },
                { "scripts", { { "type", "boolean" }, { "description", "target: true gives the scripts attached to the pick too" } } },
                { "nearby", { { "type", "boolean" }, { "description", "target: true lists the references near the player too" } } },
                { "kinds",
                    { { "type", "string" }, { "description", "target: all (the default), allButStatics, actors, items, doorsAndContainers, activatorsAndFurniture or statics" } } },
                { "within", { { "type", "integer" }, { "description", "target: how far from the player in meters, 50 by default and at most" } } },
                { "enabledOnly", { { "type", "boolean" }, { "description", "target: true leaves the disabled references out" } } },
                { "query",
                    { { "type", "string" },
                        { "description", "target: words that each start a word of the name, or the form ID of a reference or its base; none lists every one" } } },
                { "limit", { { "type", "integer" }, { "description", "target: the most to list, 50 by default, up to 1000" } } } },
            .handler = [](const nlohmann::json& args) {
                return readTargetQuery(args);
            } });
        tool.addQuery({ .name = "pointing",
            .summary = "pointing reads what the player points at while a run waits for it (run target.point, navigation.goPointed, or a spawn with where pointed)",
            .description = "aiming (whether a run waits for the player to press on something), unseenToo (whether target.point takes markers, volumes and hidden meshes "
                           "too) and on, null while the ray is on nothing: the position it met, standingSpot (where an actor placed or a player moved there stands), and "
                           "the reference and its name, null for the land and the cell's merged geometry",
            .handler = [](const nlohmann::json&) {
                return pointing::readPointing();
            } });
        tool.addQuery({ .name = "factions",
            .summary = "factions lists the load order's factions with the picked actor's rank in each, changed with run target.setFaction (faction, value 0 or 1)",
            .description = "the factions of the load order, as Target » Factions lists them: all (how many there are), actor (the picked one's name), total (how many the "
                           "query finds) and factions (at most limit, by editor ID), each its formId, editorId, name, plugin, localId, rank (the picked actor's in it, -1 for "
                           "not in it, null with no actor picked) and relation (how it treats the player: enemy, neutral, ally or friend, set with run faction.setRelation)",
            .arguments = { { "query", { { "type", "string" }, { "description", "factions: a search, as the page's: words of the editor ID or the name, or a form ID" } } },
                { "member", { { "type", "boolean" }, { "description", "factions: true lists only those the picked actor is in" } } } },
            .handler = [](const nlohmann::json& args) {
                return readFactions(args);
            } });
        tool.addQuery({ .name = "targetInventory",
            .summary = "targetInventory lists what the pick carries, with run target.equipItem and target.removeItem (item, stack)",
            .description = "the stacks the picked reference carries, as Target » Inventory lists them: of (its name), all (how many it carries), total (how many the query "
                           "finds) and items (at most limit), each its item (its form ID) and stack (its place among the item's), which the actions take, name, type, count, "
                           "equipped, equippable (the pick is an actor that can equip it) and quest (a quest holds it, so it is not removed)",
            .arguments = { { "query", { { "type", "string" }, { "description", "targetInventory: words that each start a word of the name; none lists every stack" } } } },
            .handler = [](const nlohmann::json& args) {
                return readInventory(args);
            } });
        tool.addQuery({ .name = "targetSpells",
            .summary = "targetSpells lists the picked actor's effects and spells, as spells does the player's, with run target.endEffect, target.setSpell and "
                       "target.castSpell",
            .description = "the picked actor's effects and spells, answered as spells answers the player's",
            .arguments = { { "query", { { "type", "string" }, { "description", "targetSpells: a search, as spells'" } } },
                { "every", { { "type", "boolean" }, { "description", "targetSpells: true lists the effects held off and the spells the actor does not have too" } } } },
            .handler = [](const nlohmann::json& args) {
                return effects::readSpells(args, effectsOfPick());
            } });
        tool.addQuery({ .name = "idles",
            .summary = "idles lists the load order's idle animations, one played on the picked actor with run target.playIdle (idle) and stopped with run target.stopIdle",
            .description =
                "the load order's idles, as Target » Animations lists them: playedLast (the form ID of the one played last on the picked actor, null for none), all, total (how "
                "many the query finds) and idles (at most limit), each its formId, editorId, plugin, localId, animation (its file, else the event its behavior takes, "
                "empty for a group) and hasConditions, which conditions reads with of idle",
            .arguments = { { "query", { { "type", "string" }, { "description", "idles: a search, as the page's: words of the editor ID, or a form ID" } } } },
            .handler = readIdles });
        tool.addQuery({ .name = "targetValues",
            .summary = "targetValues lists every actor value of the picked actor, as actorValues does the player's, changed with run target.setActorValue",
            .description =
                "the actor values of the load order as the picked actor has them, answered as actorValues answers the player's; put back with run target.resetActorValue",
            .arguments = { { "query", { { "type", "string" }, { "description", "targetValues: a search, as actorValues'" } } },
                { "changed", { { "type", "boolean" }, { "description", "targetValues: true lists only those changed in the session" } } } },
            .handler = [](const nlohmann::json& args) {
                const auto actor = pickedActor();
                return actor ? actor_values::readActorValues(args, *actor) : nlohmann::json{ { "error", whyNoActor() } };
            } });
    }

    /**
     * The factions and the idles can be read from now.
     */
    void TargetModule::onGameDataLoaded()
    {
        setFactionDataLoaded();
        setIdleDataLoaded();
    }

    /**
     * The factions and the idles are read as the panel's search is about to be used, which finds them.
     */
    void TargetModule::onSearchStarted()
    {
        factionIndex(common::Await::No);
        idleIndex(common::Await::No);
    }

    /**
     * Nothing is picked in a new session.
     */
    void TargetModule::onSessionLoaded()
    {
        target::onSessionLoaded();
        onFactionsSessionLoaded();
        onActorStateSessionLoaded();
        onIdlesSessionLoaded();
    }

    /**
     * The pick's outline, while the panel is open, minimized too, so the player sees it with the panel out of the way.
     */
    void TargetModule::onFrameUpdate()
    {
        if (_context.panel.isOpen()) {
            drawOutline();
        }
    }
}
