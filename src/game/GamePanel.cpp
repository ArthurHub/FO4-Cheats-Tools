#include "GamePanel.h"

#include "Config.h"
#include "areas/actors/ActorActions.h"
#include "core/common/Texts.h"
#include "core/game/PlayerNodes.h"
#include "core/imgui/controls/Controls.h"
#include "core/modsconfig/ModsConfigFO4Api.h"
#include "ui/Drawing.h"
#ifndef ENABLE_FALLOUT_VR
#include "core/game/GameUtils.h"
#include "flat/game/GameInput.h"
#include "flat/imgui/GamepadCursor.h"
#endif

namespace
{
    // the quick launch entry's function, by its name, which a button of the config spec can run too
    constexpr auto OPEN_PANEL_FUNCTION = "openPanel";

#ifndef ENABLE_FALLOUT_VR
    // Reset size and place, the button on the config spec's flat Panel page, and the settings it hands back, by their ids
    constexpr auto RESET_WINDOW_FUNCTION = "resetWindow";
    constexpr auto SCREEN_WIDTH_ID = "fScreenWidth:Panel";
    constexpr auto SCREEN_HEIGHT_ID = "fScreenHeight:Panel";
    constexpr auto SCREEN_X_ID = "fScreenX:Panel";
    constexpr auto SCREEN_Y_ID = "fScreenY:Panel";
    constexpr auto AREA_LIST_WIDTH_ID = "fAreaListWidth:Panel";
#endif

    constexpr std::string_view MAIN_MENU = "MainMenu";

#ifndef ENABLE_FALLOUT_VR
    /**
     * The minimized panel's badge on flat: the panel's title, and how to show it again, the minimize key where it has one.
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
        const auto& restoreKey = cheats_tools::g_config.minimizeKey;
        const auto restore = restoreKey.key != 0 ? common::formatText("badge.restoreKey", f4cf::input::keyComboName(restoreKey)) : common::text("badge.restore");
        ImGui::TextUnformatted(restore.c_str());
        ImGui::PopStyleColor();
    }
#endif

    /**
     * Gives the panel the config's look beyond the surface's: the framework's default theme, the design system's, with
     * the config's background opacity, which the controls, the keyboard and the panel's edge are drawn in; the area list's
     * width; and on flat the gamepad's speeds.
     */
    void applyConfigLook(cheats_tools::ui::ToolPanel& content)
    {
        using cheats_tools::g_config;
        f4cf::imgui::Theme look;
        look.glass.a = static_cast<float>(g_config.backgroundOpacity) / 255.0f;
        f4cf::imgui::controls::get().setTheme(look);
        content.setAreaListWidth(g_config.areaListWidth * f4cf::imgui::CANVAS_PIXELS_PER_UNIT);
#ifndef ENABLE_FALLOUT_VR
        f4cf::imgui::setGamepadCursor({ .cursorSpeed = g_config.gamepadCursorSpeed, .scrollSpeed = g_config.gamepadScrollSpeed });
#endif
    }
}

namespace cheats_tools
{
    /**
     * Hosts the panel's content, whose Settings, Minimize and Close are asked of the frame update.
     */
    GamePanel::GamePanel(ui::ToolPanel& content)
        : _content(content)
    {
        _content.setActions(panelActions(false));
    }

    /**
     * What the panel's title bar and front page ask of the game, each press acted on in the frame update. With
     * `settings`, the title bar's Settings too, given only once Mods Config is connected, so a game without it shows none.
     */
    ui::PanelActions GamePanel::panelActions(const bool settings)
    {
        return {
            .minimize =
                [this] {
                    _minimizeRequested = true;
                },
            .close =
                [this] {
                    _closeRequested = true;
                },
            .openSettings = settings ? std::function<void()>([this] {
                _settingsRequested = true;
            })
                                     : nullptr,
#ifndef ENABLE_FALLOUT_VR
            // on flat the mouse drags the gap beside the area list, and the width it leaves is kept
            .areaListResized =
                [](const float width) {
                    g_config.saveAreaListWidth(width / imgui::CANVAS_PIXELS_PER_UNIT);
                },
#endif
        };
    }

    /**
     * Adds the mod's entry to Mods Config's quick launch, which the Open button on the mod's page runs too, the ways to
     * open the panel but flat's keys: a press closes the menu and opens the panel on the front page, or shows a minimized one again. Before a game is loaded it is refused. Called once
     * the game has loaded, after the client connected at F4SE's kPostLoad, so the menu's API version is known: a menu of
     * version 3 gets the texts as `$` tokens, which it looks up in the mod's translation files in its language as it
     * shows them, and an older one gets them in the language loaded now. On flat it adds Reset size and place too, the
     * config spec's button. Without Mods Config nothing is called.
     */
    void GamePanel::registerQuickLaunch()
    {
        using namespace mods_config::api;
        auto& client = ModsConfigFO4Client::get();
        _content.setActions(panelActions(client.isConnected()));
        const bool tokens = client.apiVersion() >= 3;
        const auto entryText = [tokens](const std::string_view key) {
            return tokens ? "$" + std::string(key) : common::text(key);
        };
        client.addQuickLaunch(OPEN_PANEL_FUNCTION,
            { .text = entryText("quickLaunch.text"), .help = entryText("quickLaunch.help"), .buttonText = entryText("quickLaunch.button") },
            [this](const Params&) {
                if (!f4cf::game::isPlayerLoaded()) {
                    return FunctionResult{ .done = false, .message = common::text("quickLaunch.notLoaded") };
                }
                _openRequested = true;
                ModsConfigFO4Client::get().closeMenu();
                return FunctionResult{ .done = true };
            });
#ifndef ENABLE_FALLOUT_VR
        // the window's and the area list's defaults, as pending edits that the menu's Save keeps; each applied before it is
        // handed over, as the menu loads nothing for a value handed over
        client.addFunction(RESET_WINDOW_FUNCTION, [](const Params&) {
            const imgui::FlatPanelShares defaults;
            g_config.panel.window.width = defaults.width;
            g_config.panel.window.height = defaults.height;
            g_config.panel.window.centerX = defaults.centerX;
            g_config.panel.window.centerY = defaults.centerY;
            g_config.areaListWidth = AREA_LIST_WIDTH_DEFAULT;
            g_config.panelChanged = true;
            auto& menu = ModsConfigFO4Client::get();
            menu.setPendingValue(SCREEN_WIDTH_ID, defaults.width);
            menu.setPendingValue(SCREEN_HEIGHT_ID, defaults.height);
            menu.setPendingValue(SCREEN_X_ID, defaults.centerX);
            menu.setPendingValue(SCREEN_Y_ID, defaults.centerY);
            menu.setPendingValue(AREA_LIST_WIDTH_ID, AREA_LIST_WIDTH_DEFAULT);
            return FunctionResult{ .done = true };
        });
#endif
    }

    /**
     * At the panel's first open, once for the run, so the game's menus call nothing of the mod's until it is used: the
     * main menu closes the panel, as the world it acts on is left, and so does a loading screen, but for a minimized
     * panel, or one a move asked to minimize: a Go's loading screen leaves it minimized, so Restore brings it back on its
     * page. A save load still closes it (the mod's onGameSessionLoaded). The event comes on the game thread, between frames.
     */
    void GamePanel::listenForMenus()
    {
        if (std::exchange(_listeningForMenus, true)) {
            return;
        }
        logger::info("Panel: menu event sink registered");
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
     * Does what a press asked since the last frame, and on flat the panel's keys in this one: open, or show a minimized
     * panel again; close; minimize; restore.
     * Then, while the panel is shown, Back goes one step back, and closes the panel from the front page, and in VR the
     * recenter binding puts it in front of the player again. A change of the config is taken here too.
     */
    void GamePanel::onFrameUpdate()
    {
#ifndef ENABLE_FALLOUT_VR
        checkKeys();
#endif
        if (std::exchange(_openRequested, false)) {
            show();
        }
        if (!isOpen()) {
            return;
        }
        if (g_config.panelChanged.exchange(false)) {
            applyConfigLook(_content);
            _surface.applyLook(g_config.panel);
        }
        if (std::exchange(_closeRequested, false)) {
            close();
            return;
        }
        if (_aside) {
            return;
        }
        if (std::exchange(_minimizeRequested, false)) {
            setMinimized(true);
        }
        if (std::exchange(_restoreRequested, false)) {
            setMinimized(false);
        }
        // the mod's page in Mods Config, the panel minimized as it was left, so the quick launch brings it back there
        if (std::exchange(_settingsRequested, false) && !_minimized) {
            if (mods_config::api::ModsConfigFO4Client::get().openMenu()) {
                setMinimized(true);
            } else {
                logger::warn("Mods Config did not open the mod's page");
            }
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
        if (!f4cf::game::isPlayerLoaded()) {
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
     * the panel's frame is built. A loading screen that comes first minimizes it at once (listenForMenus' listener).
     * Nothing while the panel is closed or already minimized.
     */
    void GamePanel::minimizeForMove()
    {
        if (isOpen() && !_minimized) {
            _minimizeRequested = true;
        }
    }

    /**
     * Hides the panel while the player points at something in the world, one opened meanwhile too, and shows it again
     * after, on its page. A minimized one stays as it is.
     */
    void GamePanel::setAside(const bool aside)
    {
        if (std::exchange(_aside, aside) == aside) {
            return;
        }
        if (isOpen() && !_minimized) {
            _surface.setPanelShown(!aside);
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
        _content.setOpen(false);
        _minimized = false;
        _closeRequested = _minimizeRequested = _restoreRequested = _settingsRequested = false;
    }

    /**
     * Makes the panel on the front page, shown, with its wrist buttons or its badge hidden. A drag of the flat window or
     * of the VR panel's corner is kept in the config. The surface minimizes it as the player walks away from it in VR, and
     * on flat while another menu takes its input, until that menu closes.
     */
    void GamePanel::open()
    {
        logger::info("Open the panel");
        listenForMenus();
        _content.reset();
        g_config.panelChanged = false;
        applyConfigLook(_content);
        _surface.open({
                          .draw =
                              [this] {
                                  _content.draw();
#ifndef ENABLE_FALLOUT_VR
                                  _typing = ImGui::GetIO().WantTextInput;
#endif
                              },
                          .wristTitle = common::text("panel.title"),
                          .restorePressed =
                              [this] {
                                  _restoreRequested = true;
                              },
                          .exitPressed =
                              [this] {
                                  _closeRequested = true;
                              },
                          .minimizePressed =
                              [this] {
                                  _minimizeRequested = true;
                              },
#ifndef ENABLE_FALLOUT_VR
                          .drawBadge = drawBadge,
#endif
                          .windowChanged =
                              [](const f4cf::imgui::FlatPanelShares& shares) {
                                  g_config.savePanelWindow(shares);
                              },
#ifdef ENABLE_FALLOUT_VR
                          .panelResized =
                              [](const float width, const float height) {
                                  g_config.savePanelSize(width, height);
                              },
#endif
                      },
            g_config.panel);
        _open = true;
        _content.setOpen(true);
        _minimized = false;
        if (_aside) {
            _surface.setPanelShown(false);
        }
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
#ifndef ENABLE_FALLOUT_VR
        _typing = false;
#endif
    }

#ifndef ENABLE_FALLOUT_VR
    /**
     * Flat: asks for what the panel's keys pressed in this frame. The open key opens a closed panel, restores a minimized
     * one and closes a shown one; the minimize key minimizes a shown panel and restores a minimized one, and does nothing
     * while it is closed. Neither is read while Mods Config's menu is open, which picks keys, or while a text field of the panel
     * takes the typing. A closed panel opens only while no game menu takes the input, as Mods Config's open key, and with
     * a game loaded (show).
     */
    void GamePanel::checkKeys()
    {
        if ((_typing && isOpen() && !_minimized) || mods_config::api::ModsConfigFO4Client::get().isMenuOpen()) {
            return;
        }
        const auto& input = game::GameInput::get();
        const bool openPressed = input.wasPressed(g_config.openKey);
        const bool minimizePressed = !openPressed && isOpen() && input.wasPressed(g_config.minimizeKey);
        if (!openPressed && !minimizePressed) {
            return;
        }
        if (!isOpen()) {
            if (!game::isGameMenuTakingInput()) {
                _openRequested = true;
            }
        } else if (_minimized) {
            _restoreRequested = true;
        } else if (openPressed) {
            _closeRequested = true;
        } else {
            _minimizeRequested = true;
        }
    }
#endif
}
