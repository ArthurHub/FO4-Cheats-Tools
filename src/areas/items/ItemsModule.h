#pragma once

#include <memory>

#include "BulkAddsView.h"
#include "ItemBrowserView.h"
#include "ItemStatsView.h"
#include "KitsView.h"
#include "ModsView.h"
#include "PowerArmorView.h"
#include "areas/AreaModule.h"

namespace cheats_tools::areas::items
{
    /**
     * Items: the item actions, the bulk adds and Remove every item, the mods', the stats' and power armor's actions, the
     * Browser's, Mods', Stats', Power armor's, Kits' and Bulk adds' views, and the load order's items and mods, read once the game's data
     * is loaded.
     */
    class ItemsModule : public AreaModule
    {
    public:
        explicit ItemsModule(const ModuleContext& context);
        ui::Area panelArea() const override;
        void addQueries(tool::DevBenchTool& tool) override;
        void onGameDataLoaded() override;
        void onSearchStarted() override;
        void onSessionLoaded() override;

    private:
        // the Browser's view, which keeps its From, Type and amounts while the panel is closed
        std::shared_ptr<ItemBrowserView> _browserView;

        // Mods' view, which keeps the item picked and its folds for the session
        std::shared_ptr<ModsView> _modsView;

        // Stats' view, which keeps the item picked and its folds for the session
        std::shared_ptr<ItemStatsView> _statsView;

        // Power armor's view, which keeps its last Place's result while the panel is closed
        std::shared_ptr<PowerArmorView> _powerArmorView;

        // Kits' view, which keeps its folds and its last Add's result while the panel is closed
        std::shared_ptr<KitsView> _kitsView;

        // Bulk adds' view, which keeps its amounts and plugin while the panel is closed
        std::shared_ptr<BulkAddsView> _bulkAddsView;
    };
}
