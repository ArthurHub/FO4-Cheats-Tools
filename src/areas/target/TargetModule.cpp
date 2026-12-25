#include "TargetModule.h"

#include "ActorTargetActions.h"
#include "Inspector.h"
#include "ReferenceTargetActions.h"
#include "TargetActions.h"
#include "areas/pointing/Aiming.h"
#include "tool/DevBenchTool.h"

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
        const ui::RowRunner run = [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
            _context.panel.runRow(actionId, params, std::move(onResult));
        };
        _nearbyBar = std::make_shared<TargetBar>(TargetBarHost{ .target = readTarget, .run = run });
        _targetBar = std::make_shared<TargetBar>(TargetBarHost{ .target = readTarget, .run = run, .openNearby = [this] {
                                                                   _context.panel.openPageById("target", "nearby");
                                                               } });
        _inspectView = std::make_shared<InspectView>(inspectTarget);
        _nearbyView = std::make_shared<NearbyView>(NearbyHost{ .picked =
                                                                   [] {
                                                                       const auto reference = pickedReference();
                                                                       return reference ? reference->formID : 0u;
                                                                   },
            .scan = scanNearby,
            .unseenToo = pointing::unseenToo,
            .setUnseenToo = pointing::setUnseenToo,
            .run = run });
    }

    /**
     * Target: Nearby, then Actions, what is done to the pick, and Inspect, what the game has of it.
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
                           "a section (reference, base) of its lines, each its id, value and note. With nearby true, nearby: all (how many references are within 50 m), total (how "
                           "many pass), scanMs and "
                           "references, nearest first, each its formId (which target.pick takes), base, recordType, kind, name, meters and disabled",
            .arguments = { { "inspect", { { "type", "boolean" }, { "description", "target: true gives what Inspect shows of the pick too" } } },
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
    }

    /**
     * Nothing is picked in a new session.
     */
    void TargetModule::onSessionLoaded()
    {
        target::onSessionLoaded();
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
