#pragma once

#include <functional>

#include "core/game/GameMenusHandler.h"
#include "core/imgui/PanelSurface.h"
#include "ui/ToolPanel.h"

namespace cheats_tools
{
    /**
     * The panel in the game: opened from the mod's quick launch entry in Mods Config, which closes the menu, and on flat
     * by its open and minimize keys too. It hosts
     * the game-free `ui::ToolPanel` on the framework's `imgui::PanelSurface`: in VR put in front of the player and left
     * there, moved by a hold of the grip, resized by its bottom right corner, and minimized to the Restore and Exit buttons
     * on the offhand wrist, also as the player walks away from it; on flat a window on the screen, moved and resized with
     * the mouse, and minimized to a badge at the screen's top right, restored from the quick launch or the minimize key,
     * and minimized while another menu takes its input. It keeps the lifecycle, and does what a press asks in the frame
     * update, not where the press is seen.
     */
    class GamePanel
    {
    public:
        explicit GamePanel(ui::ToolPanel& content);

        void registerQuickLaunch();
        void onFrameUpdate();
        bool show();
        void close();
        void minimizeForMove();
        void setAside(bool aside);

        // told each time the panel opens, on the game thread
        void setOpenListener(std::function<void()> listener)
        {
            _openListener = std::move(listener);
        }

        [[nodiscard]] bool isOpen() const
        {
            return _open;
        }

        [[nodiscard]] bool isMinimized() const
        {
            return _minimized;
        }

    private:
        ui::PanelActions panelActions(bool settings);
        void open();
        void listenForMenus();
        void setMinimized(bool minimized);
#ifndef ENABLE_FALLOUT_VR
        void checkKeys();
#endif

        ui::ToolPanel& _content;
        f4cf::imgui::PanelSurface _surface;
        f4cf::game::GameMenusHandler _gameMenus;
        bool _listeningForMenus = false;
        bool _open = false;
        bool _minimized = false;
        // hidden as it is while the player points at something, with nothing in its place
        bool _aside = false;

        // what a press asked, done in the frame update: a quick launch press runs in Mods Config's frame, a wrist
        // button's while the UI manager goes over its elements, and the panel's while its frame is built
        bool _openRequested = false;
        bool _closeRequested = false;
        bool _minimizeRequested = false;
        bool _restoreRequested = false;
        bool _settingsRequested = false;

#ifndef ENABLE_FALLOUT_VR
        // a text field of the panel takes the typing, as its last frame left it: the keys are not read then
        bool _typing = false;
#endif

        std::function<void()> _openListener;
    };
}
