#include "CheatsToolsFO4.h"

#include "areas/Areas.h"
#include "areas/actors/CompanionActions.h"
#include "areas/developer/SessionActions.h"
#include "areas/developer/console/GameConsole.h"
#include "areas/navigation/NavigationActions.h"
#include "areas/player/PlayerActions.h"
#include "areas/world/QuestActions.h"
#include "core/game/Console.h"
#include "core/game/GameTranslations.h"
#include "core/game/PlayerNodes.h"
#include "core/perf/Perf.h"
#include "game/GameSettings.h"
#include "game/ShippedLists.h"
#include "session/Checkpoints.h"
#include "strings/ModTexts.h"
#include "ui/Pages.h"

// F4SE's entry points, which hand its calls to the mod: the framework sets up logging and the config, then calls onModLoaded
F4CF_PLUGIN_EXPORTS()

namespace cheats_tools
{
    /**
     * The mod's settings for the framework. Its trampoline holds the perk entry-point hook (`game/EntryPointHook`): its
     * branch and the thunk that runs the function's copied prologue, 43 bytes; the framework allocates its own hooks'.
     * The panel opens only from Mods Config FO4 VR's quick launch and closes the menu as it opens, which needs its API 2.
     */
    ModBase::Settings CheatsToolsFO4::settings()
    {
        return { .trampolineAllocationSize = 64, .setupMainGameLoop = true, .modsConfigMinVersion = 2 };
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
        // a move or a checkpoint's load minimizes the panel, from its row or from anywhere else, so the player sees where
        // Go took them, and Restore brings it back on its page
        _actionRegistry.addRunListener([this](const actions::Action& action, const actions::Params&, const actions::ActionResult& result) {
            if (result.isDone() && (std::ranges::contains(areas::navigation::MOVES, action.id) || action.id == areas::world::GO_TO_QUEST_TARGET ||
                                       action.id == areas::actors::ACTOR_GO_TO || action.id == areas::developer::LOAD)) {
                _gamePanel.minimizeForMove();
            }
        });
        // the panel's open puts the mod in use and reads nothing: a page's view reads its index as it is first shown, and
        // what the search finds is read as the search is first used in the session
        _gamePanel.setOpenListener([this] {
            _sessionTracker.markUsed();
        });
        _toolPanel.setSearchStartedListener([this] {
            F4CF_PERF_SCOPE("searchStarted");
            for (const auto& module : _modules) {
                module->onSearchStarted();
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
    }

    /**
     * On a new game and on every save load: reset the state of the session before. The mod's cheats are off after a
     * load, and what the game saved is its own, so nothing tracked carries over; but a checkpoint the mod loaded, which
     * the player asked for, keeps the panel minimized and what was on, turned on again once the save has loaded, the
     * game settings the mod holds and the last action. The config's god mode after a load is the player asking too: it
     * turns god mode on after any save's load, a checkpoint's among what it keeps on, and not at a new game.
     */
    void CheatsToolsFO4::onGameSessionLoaded()
    {
        std::optional<std::string> ownLoad;
        bool saveLoaded = false;
        {
            std::scoped_lock lock(_savedMutex);
            ownLoad = std::exchange(_ownLoad, std::nullopt);
            saveLoaded = std::exchange(_saveLoading, false);
            _savedNames.clear();
        }
        std::vector<std::string> keptOn;
        if (ownLoad) {
            keptOn = _sessionTracker.keepForOwnLoad();
        } else {
            _gamePanel.close();
            _sessionTracker.clear();
        }
        _toolPanel.sessionLoaded();
        for (const auto& module : _modules) {
            module->onSessionLoaded();
        }
        // a run waiting for a save does not run in another game
        showFinished(_actionRegistry.dropPending());
        const bool godModeAfterLoad = saveLoaded && g_config.godModeAfterLoad;
        if (ownLoad) {
            if (godModeAfterLoad && !std::ranges::contains(keptOn, areas::player::GOD_MODE)) {
                keptOn.emplace_back(areas::player::GOD_MODE);
            }
            turnBackOn(*ownLoad, keptOn);
        } else if (godModeAfterLoad) {
            turnOnAfterLoad();
        }
    }

    /**
     * After a checkpoint the mod loaded: turns on again what was on, and tells it as Load's result, which the help line
     * shows once the panel is restored.
     */
    void CheatsToolsFO4::turnBackOn(const std::string& save, const std::vector<std::string>& ids)
    {
        std::string names;
        for (const auto& [id, result] : _sessionTracker.turnBackOn(ids)) {
            logger::info("Load: {} turned on again: {}", id, result.message);
            if (result.isDone()) {
                names += (names.empty() ? "" : ", ") + ui::actionName(id);
            }
        }
        const auto name = session::checkpointName(save);
        auto result = actions::ActionResult::done(names.empty() ? common::formatText("session.load.loaded", name) : common::formatText("session.load.keptOn", name, names));
        logger::info("Load: {}", result.message);
        _toolPanel.showResult(areas::developer::LOAD, std::move(result));
    }

    /**
     * After a save the mod did not load, with the config's god mode after a load: turns god mode on as its switch
     * does, so On now lists it, Reset turns it off and the run puts the mod in use, which keeps a Survival save's hold.
     */
    void CheatsToolsFO4::turnOnAfterLoad()
    {
        for (const auto& [id, result] : _sessionTracker.turnBackOn({ areas::player::GOD_MODE })) {
            if (result.isDone()) {
                logger::info("After a load: {} on", id);
            } else {
                logger::warn("After a load: {} not turned on: {}", id, result.message);
            }
        }
    }

    /**
     * Every frame, from the game's main loop: the saves the game wrote end the run waiting for one of them, and the
     * cheats' holds make again the changes they took back for them; a run that waited too long fails, before the player
     * is checked, as a save can come while the player is not loaded. The areas' frame work, the holds and the held
     * settings wait until the mod is in use in the session; before, only what opens the panel runs, and what the config
     * or devbench asks for without it.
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
        if (!saved.empty()) {
            _sessionTracker.holds().gameSaved();
        }
        showFinished(_actionRegistry.update());

        const auto player = f4cf::game::getLoadedPlayer();
        if (!player) {
            logger::sampleTrace(3000, "no player data - noop");
            return;
        }
        for (const auto& module : _modules) {
            module->onEveryFrameUpdate();
        }
        if (_sessionTracker.inUse()) {
            F4CF_PERF_SCOPE("inUse");
            for (const auto& module : _modules) {
                module->onFrameUpdate();
            }
            _sessionTracker.holds().keep();
            keepHeldSettings();
        }
        _gamePanel.onFrameUpdate();
    }

    /**
     * Every HELD_CHECK_INTERVAL, while the mod holds a game setting: writes back one another mod or the console changed,
     * as Game Configuration Menu does with its own values at every load, after the mod's.
     */
    void CheatsToolsFO4::keepHeldSettings()
    {
        const auto now = std::chrono::steady_clock::now();
        if (now < _nextHeldCheck) {
            return;
        }
        _nextHeldCheck = now + HELD_CHECK_INTERVAL;
        for (const auto& name : _sessionTracker.settings().keepHeld()) {
            logger::info("Settings: {} was changed by another, set again to the mod's value", name);
        }
    }

    /**
     * F4SE's messages beyond the lifecycle: a save's name, kept for the next frame, as the registry is the game
     * thread's and the message comes on the thread that saved. Its data is the name, dataLen long, not null-terminated.
     * A load's start, whose data is the save it loads, marks whether it is a checkpoint the mod asked for. A save's
     * start, which comes on the thread that saves, has the cheats' holds take back what the save must not keep, at
     * once, as the save is written after it. On Fallout 4 VR that thread is the game's main one, the frame update's,
     * for a console save, a quicksave, an autosave and a save a script asks for, so the holds change the game's data
     * from its own thread.
     */
    void CheatsToolsFO4::onF4SEMessage(const F4SE::MessagingInterface::Message& msg)
    {
        if (msg.type == F4SE::MessagingInterface::kPreSaveGame) {
            _sessionTracker.holds().gameSaving();
            return;
        }
        if (msg.type == F4SE::MessagingInterface::kPreLoadGame) {
            const auto loading = msg.data ? std::string(static_cast<const char*>(msg.data), msg.dataLen) : std::string();
            auto own = areas::developer::takeOwnLoad(loading);
            std::scoped_lock lock(_savedMutex);
            _ownLoad = std::move(own);
            _saveLoading = true;
            return;
        }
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
