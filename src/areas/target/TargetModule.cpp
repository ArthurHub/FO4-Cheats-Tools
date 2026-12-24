#include "TargetModule.h"

#include "TargetActions.h"
#include "tool/DevBenchTool.h"

namespace cheats_tools::areas::target
{
    /**
     * Registers Pick and Clear, and makes Nearby's view and its target bar over the game.
     */
    TargetModule::TargetModule(const ModuleContext& context)
        : AreaModule(context)
    {
        registerTargetActions(context.registry, context.tracker.spawns());
        const ui::RowRunner run = [this](const std::string& actionId, const actions::ParamValues& params, ui::RowResultHandler onResult) {
            _context.panel.runRow(actionId, params, std::move(onResult));
        };
        _nearbyBar = std::make_shared<TargetBar>(TargetBarHost{ .target = readTarget, .run = run });
        _nearbyView = std::make_shared<NearbyView>(NearbyHost{ .picked =
                                                                   [] {
                                                                       const auto reference = pickedReference();
                                                                       return reference ? reference->formID : 0u;
                                                                   },
            .scan = scanNearby,
            .run = run });
    }

    /**
     * Target: Nearby.
     */
    ui::Area TargetModule::panelArea() const
    {
        return { .id = "target", .pages = { { .id = "nearby", .view = _nearbyView, .pinned = _nearbyBar } } };
    }

    /**
     * The target query: the pick, and the references near the player.
     */
    void TargetModule::addQueries(tool::DevBenchTool& tool)
    {
        tool.addQuery({ .name = "target",
            .summary = "target reads the picked reference, picked with run target.pick, and with nearby the references near the player",
            .description = "picked: the reference the target's actions act on, null for none: its formId, base, recordType, name, plugin, actor, spawned (by this "
                           "mod in this session), disabled, loaded, meters, position, care (none, questCritical or persistent) and what decides it: essential, "
                           "questObject and persistent. With nearby true, nearby: all (how many references are within 50 m), total (how many pass), scanMs and "
                           "references, nearest first, each its formId (which target.pick takes), base, recordType, kind, name, meters and disabled",
            .arguments = { { "nearby", { { "type", "boolean" }, { "description", "target: true lists the references near the player too" } } },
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
