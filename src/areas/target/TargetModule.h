#pragma once

#include <memory>

#include "FactionsView.h"
#include "InspectView.h"
#include "InventoryView.h"
#include "NearbyView.h"
#include "PickedValuesView.h"
#include "TargetBar.h"
#include "areas/AreaModule.h"
#include "areas/effects/EffectsView.h"
#include "areas/playback/PlaybackView.h"

namespace cheats_tools::areas::target
{
    /**
     * Target: a reference of the world picked from the list of what is near, shown in the target bar and outlined in the
     * world while the panel is open.
     */
    class TargetModule : public AreaModule
    {
    public:
        explicit TargetModule(const ModuleContext& context);
        ui::Area panelArea() const override;
        void addQueries(tool::DevBenchTool& tool) override;
        void onGameDataLoaded() override;
        void onSearchStarted() override;
        void onSessionLoaded() override;
        void onFrameUpdate() override;

    private:
        // Inspect's view of the pick
        std::shared_ptr<InspectView> _inspectView;
        // the target bar on Nearby, which has no Nearby button
        std::shared_ptr<TargetBar> _nearbyBar;
        // the target bar on the pages that act on the pick
        std::shared_ptr<TargetBar> _targetBar;
        // Nearby's view, which keeps its filters and folds while the game runs
        std::shared_ptr<NearbyView> _nearbyView;
        // the views of the picked actor's factions and actor values, and of what the pick carries
        std::shared_ptr<FactionsView> _factionsView;
        std::shared_ptr<PickedValuesView> _valuesView;
        std::shared_ptr<InventoryView> _inventoryView;
        std::shared_ptr<effects::EffectsView> _effectsView;
        std::shared_ptr<playback::PlaybackView> _idlesView;
    };
}
