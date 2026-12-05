#include "GamePanel.h"

#include "Config.h"
#include "areas/actors/ActorActions.h"
#include "areas/developer/SessionActions.h"
#include "core/common/Texts.h"
#include "core/modsconfig/ModsConfigFO4Api.h"
#include "ui/Drawing.h"

namespace
{
    // the quick launch entry's function, by its name, which a button of the config spec can run too
    constexpr auto OPEN_PANEL_FUNCTION = "openPanel";

    constexpr std::string_view MAIN_MENU = "MainMenu";

    bool isPlayerLoaded()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        return player && player->loadedData;
    }

#ifndef ENABLE_FALLOUT_VR
    /**
     * The minimized panel's badge on flat: the panel's title, and how to show it again.
     */
    void drawBadge()
    {
        using namespace cheats_tools::ui;
        ImGui::PushFont(nullptr, look().titleFontSize);
        ImGui::PushStyleColor(ImGuiCol_Text, colors().accent);
        ImGui::TextUnformatted(common::text("panel.title").c_str());
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImGui::PushStyleColor(ImGuiCol_Text, colors().muted);
        ImGui::TextUnformatted(common::text("badge.restore").c_str());
        ImGui::PopStyleColor();
    }
#endif
}

namespace cheats_tools
{
    /**
     * Hosts the panel's content, whose Minimize and Close are asked of the frame update.
     */
    GamePanel::GamePanel(ui::ToolPanel& content)
        : _content(content)
    {
        _content.setActions({ .minimize =
                                  [this] {
                                      _minimizeRequested = true;
                                  },
            .close =
                [this] {
                    _closeRequested = true;
                },
            .saveBlocked = areas::developer::isSurvival,
            .spawnStates = areas::actors::spawnStates });
    }

    /**
     * Adds the mod's entry to Mods Config's quick launch, the only way to open the panel: a press closes the menu and
     * opens the panel on the front page, or shows a minimized one again. Before a game is loaded it is refused. Called once
     * the game has loaded, after the client connected at F4SE's kPostLoad, so the menu's API version is known: a menu of
     * version 3 gets the texts as `$` tokens, which it looks up in the mod's translation files in its language as it
     * shows them, and an older one gets them in the language loaded now. Without Mods Config nothing is called.
     */
    void GamePanel::registerQuickLaunch()
    {
        using namespace mods_config::api;
        auto& client = ModsConfigFO4Client::get();
        const bool tokens = client.apiVersion() >= 3;
        const auto entryText = [tokens](const std::string_view key) {
            return tokens ? "$" + std::string(key) : common::text(key);
        };
        client.addQuickLaunch(OPEN_PANEL_FUNCTION,
            { .text = entryText("quickLaunch.text"), .help = entryText("quickLaunch.help"), .buttonText = entryText("quickLaunch.button") },
            [this](const Params&) {
                if (!isPlayerLoaded()) {
                    return FunctionResult{ .done = false, .message = common::text("quickLaunch.notLoaded") };
                }
                _openRequested = true;
                ModsConfigFO4Client::get().closeMenu();
                return FunctionResult{ .done = true };
            });
    }

    /**
     * Once, when the game finished loading: the main menu closes the panel, as the world it acts on is left, and so does
     * a loading screen, but for a minimized panel, or one a move asked to minimize: a Go's loading screen leaves it
     * minimized, so Restore brings it back on its page. A save load still closes it (the mod's onGameSessionLoaded). The
     * event comes on the game thread, between frames.
     */
    void GamePanel::onGameLoaded()
    {
        _gameMenus.init([this](const std::string& menu, const bool opened) {
            if (!opened || !isOpen() || (menu != RE::LoadingMenu::MENU_NAME && menu != MAIN_MENU)) {
                return;
            }
            if (menu == RE::LoadingMenu::MENU_NAME && (_minimized || _minimizeRequested)) {
                if (std::exchange(_minimizeRequested, false)) {
                    setMinimized(true);
                }
                logger::info("{} opened: the panel stays minimized", menu);
                return;
            }
            logger::info("{} opened: close the panel", menu);
            close();
        });
    }

    /**
     * Does what a press asked since the last frame: open, or show a minimized panel again; close; minimize; restore.
     * Then, while the panel is shown, Back goes one step back, and closes the panel from the front page, and in VR the
     * recenter binding puts it in front of the player again. A change of the config is taken here too.
     */
    void GamePanel::onFrameUpdate()
    {
        if (std::exchange(_openRequested, false)) {
            show();
        }
        if (!isOpen()) {
            return;
        }
        if (g_config.panelChanged.exchange(false)) {
            _surface.applyLook(g_config.panel);
        }
        if (std::exchange(_closeRequested, false)) {
            close();
            return;
        }
        if (std::exchange(_minimizeRequested, false)) {
            setMinimized(true);
        }
        if (std::exchange(_restoreRequested, false)) {
            setMinimized(false);
        }
        if (_minimized) {
            return;
        }
        if (_surface.backPressed() && !_content.back()) {
            close();
            return;
        }
#ifdef ENABLE_FALLOUT_VR
        if (input::controllers().check(g_config.panel.recenterBinding)) {
            _surface.recenter();
        }
#endif
    }

    /**
     * Opens the panel on the front page, or shows it again while minimized, at once: for a caller on the game thread
     * between frames, as the frame update and devbench. Refused, false, while no game is loaded.
     */
    bool GamePanel::show()
    {
        if (!isPlayerLoaded()) {
            return false;
        }
        if (!isOpen()) {
            open();
        } else if (_minimized) {
            setMinimized(false);
        }
        return true;
    }

    /**
     * Asks the frame update to minimize the panel, as a move the player made from it is done: a press of Go runs while
     * the panel's frame is built. A loading screen that comes first minimizes it at once (onGameLoaded's listener).
     * Nothing while the panel is closed or already minimized.
     */
    void GamePanel::minimizeForMove()
    {
        if (isOpen() && !_minimized) {
            _minimizeRequested = true;
        }
    }

    /**
     * Closes the panel, and its wrist buttons or its badge. The next open starts on the front page.
     */
    void GamePanel::close()
    {
        if (!isOpen()) {
            return;
        }
        logger::info("Close the panel");
        _surface.close();
        _open = false;
        _minimized = false;
        _closeRequested = _minimizeRequested = _restoreRequested = false;
    }

    /**
     * Makes the panel on the front page, shown, with its wrist buttons or its badge hidden. A drag of the flat window is
     * kept in the config.
     */
    void GamePanel::open()
    {
        logger::info("Open the panel");
        _content.reset();
        g_config.panelChanged = false;
        _surface.open({ .draw =
                              [this] {
                                  _content.draw();
                              },
                          .wristTitle = common::text("panel.title"),
                          .restoreText = common::text("wrist.restore"),
                          .exitText = common::text("wrist.exit"),
                          .restorePressed =
                              [this] {
                                  _restoreRequested = true;
                              },
                          .exitPressed =
                              [this] {
                                  _closeRequested = true;
                              },
#ifndef ENABLE_FALLOUT_VR
                          .drawBadge = drawBadge,
#endif
                          .windowChanged =
                              [](const f4cf::imgui::FlatPanelShares& shares) {
                                  g_config.savePanelWindow(shares);
                              } },
            g_config.panel);
        _open = true;
        _minimized = false;
        if (_openListener) {
            _openListener();
        }
    }

    /**
     * Hides the panel as it is, its confirmation dropped, or shows it again.
     */
    void GamePanel::setMinimized(const bool minimized)
    {
        if (minimized) {
            _content.dropConfirmation();
        }
        _surface.setPanelShown(!minimized);
        _surface.setMinimizedShown(minimized);
        _minimized = minimized;
    }
}
