#pragma once

#include <memory>
#include <vector>

#include "actions/ActionRegistry.h"
#include "actions/SessionTracker.h"
#include "areas/conditions/ConditionForms.h"
#include "ui/Pages.h"
#include "ui/ToolPanel.h"

namespace cheats_tools::tool
{
    class DevBenchTool;
}

namespace cheats_tools::areas
{
    /**
     * What the mod gives each area module: the registry its actions go into, the session tracker that holds the game
     * settings they change and the spawns, and the panel, which tells a run's result.
     */
    struct ModuleContext
    {
        actions::ActionRegistry& registry;
        actions::SessionTracker& tracker;
        ui::ToolPanel& panel;
    };

    /**
     * An area module: one area of the panel, everything it brings to the mod. Constructed once at the mod's load, it
     * registers its actions and makes its pages' views with their game hosts; the mod calls its hooks for every module
     * in the area list's order and has it add its devbench queries, so the mod class knows no area by name. A hook a module does not need does nothing.
     */
    class AreaModule
    {
    public:
        explicit AreaModule(const ModuleContext& context)
            : _context(context)
        {}

        virtual ~AreaModule() = default;

        AreaModule(const AreaModule&) = delete;
        AreaModule& operator=(const AreaModule&) = delete;

        // the area in the area list, its pages and rows; built again as the config changes, so a row the config shows
        // comes and goes
        [[nodiscard]] virtual ui::Area panelArea() const = 0;

        // adds its devbench queries to the mod's tool, once at load, before the tool registers
        virtual void addQueries([[maybe_unused]] tool::DevBenchTool& tool)
        {}

        // once, when the game's data is loaded, from when the load order's indexes can be read (LoadOrderIndex)
        virtual void onGameDataLoaded()
        {}

        // the panel's search is about to be used, at the search field's first focus in the session, or its first query
        // where no focus came first (ToolPanel, once a session): what the search finds beside the load order's indexes, whose
        // reads start by themselves (InSearch), is read now, so the wait comes as the player starts to type
        virtual void onSearchStarted()
        {}

        // a new game or a save loaded: what the session before held is let go
        virtual void onSessionLoaded()
        {}

        // every frame while the player is loaded and the mod is in use in the session (SessionTracker::inUse)
        virtual void onFrameUpdate()
        {}

        // every frame while the player is loaded, the mod in use or not: only what the config or devbench asks for
        // without the panel, a flag test while they ask nothing
        virtual void onEveryFrameUpdate()
        {}

    protected:
        [[nodiscard]] ui::RowRunner rowRunner() const;
        [[nodiscard]] ui::RowRunner valueRunner() const;
        [[nodiscard]] conditions::OpenConditions conditionsOpener() const;

        ModuleContext _context;
    };
}
