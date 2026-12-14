#pragma once

#include <memory>

#include <nlohmann/json.hpp>

#include "CheckpointsView.h"
#include "SavesView.h"
#include "areas/AreaModule.h"
#include "console/ConsoleView.h"
#include "debugviews/DamageView.h"

namespace cheats_tools::areas::developer
{
    /**
     * Developer: the session's actions (Where am I, Save, Load, Delete, Rerun), the console, the Console and Checkpoints
     * pages' views, and the front page's Saves.
     */
    class DeveloperModule : public AreaModule
    {
    public:
        explicit DeveloperModule(const ModuleContext& context);
        ui::Area panelArea() const override;
        void addQueries(tool::DevBenchTool& tool) override;
        void onSearchStarted() override;
        void onSessionLoaded() override;
        void onFrameUpdate() override;
        void onEveryFrameUpdate() override;

    private:
        nlohmann::json readCommandLine(const nlohmann::json& args);

        // the Console page's view, which keeps its output and history while the panel is closed
        std::shared_ptr<console::ConsoleView> _consoleView;

        // the Checkpoints page's view, which keeps Save here's name and the last results while the panel is closed
        std::shared_ptr<CheckpointsView> _checkpointsView;

        // the Damage page's view, which keeps its switch's last result while the panel is closed
        std::shared_ptr<debugviews::DamageView> _damageView;

        // the front page's Saves, which keeps Save here's name and the last Load's result while the panel is closed
        std::shared_ptr<SavesView> _savesView;
    };
}
