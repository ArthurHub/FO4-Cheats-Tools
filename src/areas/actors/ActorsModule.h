#pragma once

#include <memory>

#include "CompanionsView.h"
#include "NpcSpawnView.h"
#include "SpawnedView.h"
#include "VendorsView.h"
#include "areas/AreaModule.h"

namespace cheats_tools::areas::actors
{
    /**
     * Actors: Spawn and Remove, into the session tracker's spawns, Spawn's view, and the NPC records, read once the
     * game's data is loaded; Companions, the companion with the player's cheats, its next affinity talk, and Bring and Go; Vendors, Bring and Go.
     */
    class ActorsModule : public AreaModule
    {
    public:
        explicit ActorsModule(const ModuleContext& context);
        ui::Area panelArea() const override;
        void addQueries(tool::DevBenchTool& tool) override;
        void onGameDataLoaded() override;
        void onSearchStarted() override;
        void onSessionLoaded() override;
        void onFrameUpdate() override;

    private:
        // Spawn's view, which keeps its From, Type, Spawn as and amounts while the panel is closed
        std::shared_ptr<NpcSpawnView> _spawnView;
        // Companions' view, which keeps its folds while the game runs
        std::shared_ptr<CompanionsView> _companionsView;
        // Vendors' view, which keeps its folds while the game runs
        std::shared_ptr<VendorsView> _vendorsView;
        // the front page's Spawned this session
        std::shared_ptr<SpawnedView> _spawnedView;
    };
}
