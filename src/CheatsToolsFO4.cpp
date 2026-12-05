#include "CheatsToolsFO4.h"

#include "areas/Areas.h"
#include "areas/developer/console/GameConsole.h"
#include "areas/navigation/NavigationActions.h"
#include "core/game/Console.h"
#include "core/game/GameTranslations.h"
#include "game/GameSettings.h"
#include "game/ShippedLists.h"
#include "strings/ModTexts.h"

// F4SE's entry points, which hand its calls to the mod: the framework sets up logging and the config, then calls onModLoaded
F4CF_PLUGIN_EXPORTS()

namespace cheats_tools
{
    /**
     * The mod's settings for the framework. No trampoline of its own: the mod hooks nothing, and the framework allocates
     * its own hooks'. The panel opens only from Mods Config FO4 VR's quick launch and closes the menu as it opens, which
     * needs its API 2. Rendering is built before the game leaves the main menu, as the panel draws with it.
     */
    ModBase::Settings CheatsToolsFO4::settings()
    {
        return { .trampolineAllocationSize = 0, .setupMainGameLoop = true, .preloadRendering = true, .modsConfigMinVersion = 2 };
    }

    /**
     * F4SE load, before the game's data loads: the held settings' way into the game, the actions and the panel's areas,
     * and the mod's devbench tool.
     */
    void CheatsToolsFO4::onModLoaded(const F4SE::LoadInterface*)
    {
        _sessionTracker.settings().setAccess(game::settingAccess());
        _modules = areas::makeModules({ .registry = _actionRegistry, .tracker = _sessionTracker, .panel = _toolPanel });
        ui::setFavoriteStars(&_favoriteStars);
        _toolPanel.setAreas(areas::panelAreas(_modules));
        // on the game thread, before the next frame: a row the config shows comes and goes with it
        g_config.subscribeForConfigChangedEvent("CheatsToolsFO4VR_areas", [this](const std::string&) {
            _toolPanel.setAreas(areas::panelAreas(_modules));
        });
        // a move minimizes the panel, from its row or from anywhere else, so the player sees where Go took them
        _actionRegistry.addRunListener([this](const actions::Action& action, const actions::Params&, const actions::ActionResult& result) {
            if (result.isDone() && std::ranges::contains(areas::navigation::MOVES, action.id)) {
                _gamePanel.minimizeForMove();
            }
        });
        // what the search finds is read as the panel opens, so its search finds it from the first open on
        _gamePanel.setOpenListener([this] {
            for (const auto& module : _modules) {
                module->onPanelOpened();
            }
        });

        _devBenchTool.setHost({ .isOpen =
                                    [this] {
                                        return _gamePanel.isOpen();
                                    },
            .isMinimized =
                [this] {
                    return _gamePanel.isMinimized();
                },
            .show =
                [this] {
                    return _gamePanel.show();
                },
            .close =
                [this] {
                    _gamePanel.close();
                } });
        _devBenchTool.setConsole({ .startCapture =
                                       [] {
                                           return f4cf::game::console::startCapture();
                                       },
            .isCapturing =
                [] {
                    return f4cf::game::console::isCapturing();
                },
            .selectedReference =
                [] {
                    return areas::developer::console::selectedReference();
                },
            .lines = &f4cf::game::console::lines() });
        for (const auto& module : _modules) {
            module->addQueries(_devBenchTool);
        }
        _devBenchTool.registerTool();
    }

    /**
     * Once, when the game finishes loading: the texts in the game's language (Mods Config FO4 VR's menu's, where it gives
     * one), the quick launch entry, which names them, the list files' buttons of the mod's Mods Config page, then what lives for the whole run, such as the VR UI.
     */
    void CheatsToolsFO4::onGameLoaded()
    {
        strings::loadTexts(f4cf::game::gameLanguage());
        _gamePanel.registerQuickLaunch();
        game::registerShippedLists();
        for (const auto& module : _modules) {
            module->onGameDataLoaded();
        }
        _gamePanel.onGameLoaded();
    }

    /**
     * On a new game and on every save load: reset the state of the session before. The mod's cheats are off after a
     * load, and what the game saved is its own, so nothing tracked carries over.
     */
    void CheatsToolsFO4::onGameSessionLoaded()
    {
        _gamePanel.close();
        _sessionTracker.clear();
        for (const auto& module : _modules) {
            module->onSessionLoaded();
        }
        {
            std::scoped_lock lock(_savedMutex);
            _savedNames.clear();
        }
        // a run waiting for a save does not run in another game
        showFinished(_actionRegistry.dropPending());
    }

    /**
     * Every frame, from the game's main loop: the saves the game wrote end the run waiting for one of them, and a run
     * that waited too long fails, before the player is checked, as a save can come while the player is not loaded.
     */
    void CheatsToolsFO4::onFrameUpdate()
    {
        std::vector<std::string> saved;
        {
            std::scoped_lock lock(_savedMutex);
            saved.swap(_savedNames);
        }
        for (const auto& name : saved) {
            showFinished(_actionRegistry.onGameSaved(name));
        }
        showFinished(_actionRegistry.update());

        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->loadedData) {
            logger::sampleInfo(3000, "no player data - noop");
            return;
        }
        for (const auto& module : _modules) {
            module->onFrameUpdate();
        }
        _gamePanel.onFrameUpdate();
    }

    /**
     * F4SE's messages beyond the lifecycle: a save's name, kept for the next frame, as the registry is the game
     * thread's and the message comes on the thread that saved. Its data is the name, dataLen long, not null-terminated.
     */
    void CheatsToolsFO4::onF4SEMessage(const F4SE::MessagingInterface::Message& msg)
    {
        if (msg.type != F4SE::MessagingInterface::kPostSaveGame || !msg.data) {
            return;
        }
        std::scoped_lock lock(_savedMutex);
        _savedNames.emplace_back(static_cast<const char*>(msg.data), msg.dataLen);
    }

    /**
     * Shows each final result of a run that was pending as a run's, kept with its row and told by the help line.
     */
    void CheatsToolsFO4::showFinished(const std::vector<actions::FinishedRun>& finished)
    {
        for (const auto& run : finished) {
            logger::info("Pending run of {} ended: {}", run.actionId, run.result.message);
            _toolPanel.showResult(run.actionId, run.result);
        }
    }
}
