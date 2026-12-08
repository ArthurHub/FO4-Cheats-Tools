#pragma once

#include <memory>

#include "CheckpointsView.h"
#include "areas/AreaModule.h"
#include "console/ConsoleView.h"

namespace cheats_tools::areas::developer
{
    /**
     * Developer: the session's actions (Where am I, Save, Load, Rerun), the console, and the Console and Checkpoints
     * pages' views.
     */
    class DeveloperModule : public AreaModule
    {
    public:
        explicit DeveloperModule(const ModuleContext& context);
        ui::Area panelArea() const override;
        void addQueries(tool::DevBenchTool& tool) override;

    private:
        // the Console page's view, which keeps its output and history while the panel is closed
        std::shared_ptr<console::ConsoleView> _consoleView;

        // the Checkpoints page's view, which keeps Save here's name and the last results while the panel is closed
        std::shared_ptr<CheckpointsView> _checkpointsView;
    };
}
