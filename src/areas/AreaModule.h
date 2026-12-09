#pragma once

#include <memory>
#include <vector>

#include "actions/ActionRegistry.h"
#include "actions/SessionTracker.h"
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

        // once, when the game's data is loaded: what reads the load order may read it from then on
        virtual void onGameDataLoaded()
        {}

        // the panel opens: what the search finds is read now, so it finds it from the first open on
        virtual void onPanelOpened()
        {}

        // a new game or a save loaded: what the session before held is let go
        virtual void onSessionLoaded()
        {}

        // every frame while the player is loaded
        virtual void onFrameUpdate()
        {}

        // F4SE's pre-save message, on the thread that saves, before the save is written: what the save must not keep is
        // put back
        virtual void onGameSaving()
        {}

        // on the frame after a save is written: what was put back for it is changed again
        virtual void onGameSaved()
        {}

    protected:
        ModuleContext _context;
    };
}
