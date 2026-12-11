#pragma once

#include <memory>

#include "PerksView.h"
#include "ReputationView.h"
#include "areas/AreaModule.h"

namespace cheats_tools::areas::player
{
    /**
     * Player: the cheats and values, their pages, and the perk chart, read once the game's data is loaded, with its
     * page's view.
     */
    class PlayerModule : public AreaModule
    {
    public:
        explicit PlayerModule(const ModuleContext& context);
        ui::Area panelArea() const override;
        void addQueries(tool::DevBenchTool& tool) override;
        void onGameDataLoaded() override;
        void onPanelOpened() override;
        void onSessionLoaded() override;
        void onFrameUpdate() override;
        void onGameSaving() override;
        void onGameSaved() override;

    private:
        // Perks' view, which keeps its folds while the panel is closed
        std::shared_ptr<PerksView> _perksView;
        std::shared_ptr<ReputationView> _reputationView;
    };
}
