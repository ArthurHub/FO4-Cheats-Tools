#pragma once

#include <chrono>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "Config.h"
#include "actions/ActionRegistry.h"
#include "actions/SessionTracker.h"
#include "areas/AreaModule.h"
#include "areas/favorites/FavoriteActions.h"
#include "core/ModBase.h"
#include "game/GamePanel.h"
#include "tool/DevBenchTool.h"
#include "ui/FavoriteStars.h"
#include "ui/ToolPanel.h"

namespace cheats_tools
{
    class CheatsToolsFO4 : public ModBase
    {
    public:
        CheatsToolsFO4()
            : ModBase(Version::PROJECT, Version::NAME, &g_config, settings())
        {}

        [[nodiscard]] actions::ActionRegistry& actionRegistry()
        {
            return _actionRegistry;
        }

        [[nodiscard]] actions::SessionTracker& sessionTracker()
        {
            return _sessionTracker;
        }

    protected:
        static Settings settings();

        virtual void onModLoaded(const F4SE::LoadInterface* f4SE) override;
        virtual void onGameLoaded() override;
        virtual void onGameSessionLoaded() override;
        virtual void onFrameUpdate() override;
        virtual void onF4SEMessage(const F4SE::MessagingInterface::Message& msg) override;

    private:
        void showFinished(const std::vector<actions::FinishedRun>& finished);
        void turnBackOn(const std::string& save, const std::vector<std::string>& ids);
        void turnOnAfterLoad();
        void keepHeldSettings();

        // every operation of the mod, which the panel and devbench run; the tracker follows its runs, so it comes after
        actions::ActionRegistry _actionRegistry;
        actions::SessionTracker _sessionTracker{ _actionRegistry };

        // the rows' favorite stars over the favorites file, which follow every run of the favorites' actions
        ui::FavoriteStars _favoriteStars{ _actionRegistry, [] {
                                             return areas::favorites::readFavoritesFile();
                                         } };

        // the panel, game-free, and the host that puts it in the world
        ui::ToolPanel _toolPanel{ _actionRegistry, _sessionTracker };
        GamePanel _gamePanel{ _toolPanel };

        // the area modules, in the area list's order, made at the mod's load; the mod calls each one's hooks
        std::vector<std::unique_ptr<areas::AreaModule>> _modules;

        // the mod's devbench actions, which run the same actions and drive the same panel
        tool::DevBenchTool _devBenchTool{ _actionRegistry, _sessionTracker, _toolPanel };

        // the names of the saves the game wrote since the last frame, handed to the registry on the game thread
        std::mutex _savedMutex;
        std::vector<std::string> _savedNames;

        // how often the game settings the mod holds are checked against another mod or the console, and when next
        static constexpr std::chrono::milliseconds HELD_CHECK_INTERVAL{ 500 };
        std::chrono::steady_clock::time_point _nextHeldCheck;

        // the checkpoint loading where the load starting is the mod's own (F4SE's pre-load message), until it has loaded
        std::optional<std::string> _ownLoad;
        // whether the session starting is a save's load (F4SE's pre-load message), not a new game, until it has loaded
        bool _saveLoading = false;
    };

    // The mod's one instance: ModBase::get(), which the F4SE exports call
    inline CheatsToolsFO4 g_cheatsToolsFO4;
}
