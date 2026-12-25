#pragma once

#include <memory>

#include "ObjectsView.h"
#include "QuestPageView.h"
#include "QuestsView.h"
#include "WeatherView.h"
#include "WorkshopsView.h"
#include "areas/AreaModule.h"

namespace cheats_tools::areas::world
{
    /**
     * World: the date and time, the weather, the difficulty and the quests, their pages, Weather's and Quests' views,
     * and the weathers and quests, read once the game's data is loaded.
     */
    class WorldModule : public AreaModule
    {
    public:
        explicit WorldModule(const ModuleContext& context);
        ui::Area panelArea() const override;
        void addQueries(tool::DevBenchTool& tool) override;
        void onGameDataLoaded() override;
        void onSearchStarted() override;
        void onSessionLoaded() override;
        void onFrameUpdate() override;
        void onEveryFrameUpdate() override;

    private:
        bool openQuest(std::uint32_t formId);

        // Weather's view, which keeps its folds and Blend in while the panel is closed
        std::shared_ptr<WeatherView> _weatherView;
        // Quests' view, which keeps its filters and folds while the panel is closed
        std::shared_ptr<QuestsView> _questsView;
        // Objects' view, which keeps its filters and folds while the panel is closed
        std::shared_ptr<ObjectsView> _objectsView;
        std::shared_ptr<WorkshopsView> _workshopsView;
        // a quest's page, under Quests, which its Open shows a quest on
        std::shared_ptr<QuestPageView> _questPage;
    };
}
