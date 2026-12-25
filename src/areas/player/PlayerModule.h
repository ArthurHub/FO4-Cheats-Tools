#pragma once

#include <memory>

#include "PerksView.h"
#include "ReputationView.h"
#include "areas/AreaModule.h"
#include "areas/ValuesView.h"
#include "areas/effects/EffectsView.h"

namespace cheats_tools::areas::player
{
    /**
     * Player: the cheats and values, their pages, and the perk chart and the actor values, read once the game's data
     * is loaded, with their pages' views.
     */
    class PlayerModule : public AreaModule
    {
    public:
        explicit PlayerModule(const ModuleContext& context);
        ui::Area panelArea() const override;
        void addQueries(tool::DevBenchTool& tool) override;
        void onGameDataLoaded() override;
        void onSearchStarted() override;
        void onSessionLoaded() override;
        void onFrameUpdate() override;

    private:
        // Perks' view, which keeps its folds while the panel is closed
        std::shared_ptr<PerksView> _perksView;
        std::shared_ptr<ReputationView> _reputationView;
        // Actor values' view, which keeps its filters while the panel is closed
        std::shared_ptr<ValuesView> _actorValuesView;
        std::shared_ptr<effects::EffectsView> _effectsView;
    };
}
