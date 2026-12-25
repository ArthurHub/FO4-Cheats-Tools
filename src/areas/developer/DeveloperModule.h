#pragma once

#include <memory>

#include <nlohmann/json.hpp>

#include "CheckpointsView.h"
#include "SavesView.h"
#include "areas/AreaModule.h"
#include "areas/ValuesView.h"
#include "areas/conditions/ConditionsView.h"
#include "areas/playback/PlaybackView.h"
#include "changes/ChangesView.h"
#include "console/ConsoleView.h"
#include "debugviews/DamageView.h"
#include "events/EventsView.h"
#include "lists/ListsView.h"
#include "settings/SettingsView.h"

namespace cheats_tools::areas::developer
{
    /**
     * Developer: the session's actions (Where am I, Save, Load, Delete), the console, the Console and Checkpoints
     * pages' views, the leveled lists with their pages, the globals, the game settings, the conditions, the game's
     * events, what changed since a mark, the sounds, and the front page's Saves.
     */
    class DeveloperModule : public AreaModule
    {
    public:
        explicit DeveloperModule(const ModuleContext& context);
        ui::Area panelArea() const override;
        void addQueries(tool::DevBenchTool& tool) override;
        void onGameDataLoaded() override;
        void onSearchStarted() override;
        void onSessionLoaded() override;
        void onFrameUpdate() override;
        void onEveryFrameUpdate() override;

    private:
        nlohmann::json readCommandLine(const nlohmann::json& args);
        bool openList(std::uint32_t formId);

        // the Console page's view, which keeps its output and history while the panel is closed
        std::shared_ptr<console::ConsoleView> _consoleView;

        // the Checkpoints page's view, which keeps Save here's name and the last results while the panel is closed
        std::shared_ptr<CheckpointsView> _checkpointsView;

        // the Damage page's view, which keeps its switch's last result while the panel is closed
        std::shared_ptr<debugviews::DamageView> _damageView;

        // the Leveled lists page's view, which keeps its filters while the panel is closed; each list's page is its own
        std::shared_ptr<lists::ListsView> _listsView;

        // the Globals and the Game settings pages' views, which keep their filters while the panel is closed
        std::shared_ptr<ValuesView> _globalsView;
        std::shared_ptr<settings::SettingsView> _settingsView;

        // the Conditions page's view; each owner's page is its own
        std::shared_ptr<conditions::ConditionsView> _conditionsView;

        // the Events page's view, which keeps its switch's last result while the panel is closed
        std::shared_ptr<events::EventsView> _eventsView;

        // the What changed page's view, which keeps its folds and last result while the panel is closed
        std::shared_ptr<changes::ChangesView> _changesView;

        // the Sounds page's view, which keeps its choices while the panel is closed
        std::shared_ptr<playback::PlaybackView> _soundsView;

        // the front page's Saves, which keeps Save here's name and the last Load's result while the panel is closed
        std::shared_ptr<SavesView> _savesView;
    };
}
