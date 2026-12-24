#pragma once

#include <memory>

#include "NearbyView.h"
#include "TargetBar.h"
#include "areas/AreaModule.h"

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
        void onSessionLoaded() override;
        void onFrameUpdate() override;

    private:
        // the target bar on Nearby, which has no Nearby button
        std::shared_ptr<TargetBar> _nearbyBar;
        // Nearby's view, which keeps its filters and folds while the game runs
        std::shared_ptr<NearbyView> _nearbyView;
    };
}
