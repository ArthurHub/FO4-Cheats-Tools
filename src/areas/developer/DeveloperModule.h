#pragma once

#include <memory>

#include "areas/AreaModule.h"
#include "console/ConsoleView.h"

namespace cheats_tools::areas::developer
{
    /**
     * Developer: the session's actions (Where am I, Save, Rerun), the console, and the Console page's view.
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
    };
}
